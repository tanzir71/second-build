// Door Hand, phone side of the link. The message format is explained in
// ../firmware/door_hand/lock_protocol.h. Nothing here needs a library.
(function (root) {
  "use strict";

  const K = new Uint32Array(64);
  const H0 = new Uint32Array(8);
  (function () {
    let n = 0;
    for (let c = 2; n < 64; c++) {
      let prime = true;
      for (let f = 2; f * f <= c; f++) if (c % f === 0) { prime = false; break; }
      if (!prime) continue;
      if (n < 8) H0[n] = (Math.sqrt(c) % 1) * 4294967296;
      K[n++] = (Math.cbrt(c) % 1) * 4294967296;
    }
  })();

  // A phone browser only offers its built-in crypto on https pages, and the lock's own page is http.
  function sha256(bytes) {
    const h = H0.slice(), w = new Uint32Array(64);
    const size = ((bytes.length + 9 + 63) >> 6) << 6;
    const m = new Uint8Array(size);
    m.set(bytes);
    m[bytes.length] = 0x80;
    const v = new DataView(m.buffer);
    v.setUint32(size - 4, bytes.length * 8);
    const rot = (x, n) => (x >>> n) | (x << (32 - n));
    for (let o = 0; o < size; o += 64) {
      for (let i = 0; i < 16; i++) w[i] = v.getUint32(o + i * 4);
      for (let i = 16; i < 64; i++) {
        const a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (rot(a, 7) ^ rot(a, 18) ^ (a >>> 3)) + w[i - 7] + (rot(b, 17) ^ rot(b, 19) ^ (b >>> 10));
      }
      let [a, b, c, d, e, f, g, x] = h;
      for (let i = 0; i < 64; i++) {
        const t1 = (x + (rot(e, 6) ^ rot(e, 11) ^ rot(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i]) | 0;
        const t2 = ((rot(a, 2) ^ rot(a, 13) ^ rot(a, 22)) + ((a & b) ^ (a & c) ^ (b & c))) | 0;
        x = g; g = f; f = e; e = (d + t1) | 0; d = c; c = b; b = a; a = (t1 + t2) | 0;
      }
      [a, b, c, d, e, f, g, x].forEach((y, i) => { h[i] += y; });
    }
    const out = new Uint8Array(32), ov = new DataView(out.buffer);
    h.forEach((y, i) => ov.setUint32(i * 4, y));
    return out;
  }

  const text = (s) => new TextEncoder().encode(s);
  const hex = (b) => Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
  const unhex = (s) => Uint8Array.from(s.match(/../g) || [], (x) => parseInt(x, 16));

  function hmac(key, msg) {
    const block = new Uint8Array(64);
    block.set(key.length > 64 ? sha256(key) : key);
    const join = (pad, data) => {
      const a = new Uint8Array(64 + data.length);
      block.forEach((x, i) => { a[i] = x ^ pad; });
      a.set(data, 64);
      return a;
    };
    return sha256(join(0x5c, sha256(join(0x36, msg))));
  }

  const sign = (key, s) => hmac(key, text(s));
  const xor = (data, pad) => data.map((x, i) => x ^ pad[i]);
  function randomHex(n) { const b = new Uint8Array(n); root.crypto.getRandomValues(b); return hex(b); }

  // Code printed by the lock over USB: DH1|lock id|key number|key|server address|user|password
  function readCode(code) {
    const p = code.trim().split("|");
    if (p[0] !== "DH1" || !/^[0-9a-f]{12}$/.test(p[1]) || !/^[0-3]$/.test(p[2]) || !/^[0-9a-f]{32}$/.test(p[3])) return null;
    return { lock: p[1], slot: p[2], key: p[3], url: p[4] || "", user: p[5] || "", pass: p.slice(6).join("|") };
  }

  function makeCommand(cfg, session, nonce, cmd) {
    const key = unhex(cfg.key), body = new Uint8Array(8);
    body.set(text(cmd));
    const sealed = hex(xor(body, sign(key, "KC|" + nonce)));
    return ["C", session, cfg.slot, sealed, hex(sign(key, ["C", cfg.lock, session, nonce, cfg.slot, sealed].join("|")))].join("|");
  }

  // Returns the result text, or null when the answer was not signed by the lock.
  function readResult(cfg, session, nonce, msg) {
    const p = msg.split("|"), key = unhex(cfg.key);
    if (p.length !== 4 || p[0] !== "R" || p[1] !== session) return null;
    if (p[3] !== hex(sign(key, ["R", cfg.lock, session, nonce, p[2]].join("|")))) return null;
    return new TextDecoder().decode(xor(unhex(p[2]), sign(key, "KR|" + nonce))).replace(/\0+$/, "");
  }

  // A small MQTT 3.1.1 client over WebSocket: connect, subscribe to one topic, publish.
  function mqtt(cfg, onMessage) {
    const str = (s) => { const b = text(s); return [b.length >> 8, b.length & 255, ...b]; };
    const packet = (type, body) => {
      const len = [];
      let n = body.length;
      do { let d = n % 128; n = n >> 7; if (n) d |= 128; len.push(d); } while (n);
      return new Uint8Array([type, ...len, ...body]);
    };
    return new Promise((resolve, reject) => {
      const ws = new root.WebSocket(cfg.url, "mqtt");
      ws.binaryType = "arraybuffer";
      let buf = new Uint8Array(0);
      const topic = "doorhand/" + cfg.lock;
      const api = {
        publish: (m) => ws.send(packet(0x30, [...str(topic + "/in"), ...text(m)])),
        close: () => ws.close(),
      };
      ws.onerror = () => reject(new Error("The message server did not answer."));
      ws.onclose = () => reject(new Error("The message server closed the connection."));
      ws.onopen = () => {
        const flags = 0x02 | (cfg.user ? 0x80 : 0) | (cfg.pass ? 0x40 : 0);
        ws.send(packet(0x10, [...str("MQTT"), 4, flags, 0, 30, ...str("dh" + randomHex(6)), ...(cfg.user ? str(cfg.user) : []), ...(cfg.pass ? str(cfg.pass) : [])]));
      };
      ws.onmessage = (e) => {
        const next = new Uint8Array(buf.length + e.data.byteLength);
        next.set(buf);
        next.set(new Uint8Array(e.data), buf.length);
        buf = next;
        for (;;) {
          let len = 0, at = 1, shift = 0, b;
          do { if (at >= buf.length) return; b = buf[at++]; len += (b & 127) << shift; shift += 7; } while (b & 128);
          if (buf.length < at + len) return;
          const type = buf[0] >> 4, body = buf.slice(at, at + len);
          buf = buf.slice(at + len);
          if (type === 2) {
            if (body[1] !== 0) { reject(new Error("The message server refused the name or password.")); return ws.close(); }
            ws.send(packet(0x82, [0, 1, ...str(topic + "/out"), 0]));
          } else if (type === 9) resolve(api);
          else if (type === 3) onMessage(new TextDecoder().decode(body.slice(2 + (body[0] << 8 | body[1]))));
        }
      };
    });
  }

  // Sends one command and returns the signed result.
  async function run(cfg, cmd, local) {
    const session = randomHex(4);
    if (local) {
      const post = async (m) => (await root.fetch("/m", { method: "POST", headers: { "Content-Type": "text/plain" }, body: m })).text();
      const n = (await post("H|" + session)).split("|");
      if (n[0] !== "N" || n[1] !== session) throw new Error("The lock did not answer.");
      const r = readResult(cfg, session, n[2], await post(makeCommand(cfg, session, n[2], cmd)));
      if (r === null) throw new Error("The lock did not accept this key.");
      return r;
    }
    let nonce = null, link, done, fail;
    const result = new Promise((a, b) => { done = a; fail = b; });
    result.catch(() => {});
    const timer = root.setTimeout(() => fail(new Error(nonce ? "The lock did not accept this key, or it lost its connection." : "The lock is not online.")), 20000);
    try {
      link = await mqtt(cfg, (m) => {
        const p = m.split("|");
        if (p[1] !== session) return;
        if (p[0] === "N" && !nonce && /^[0-9a-f]{32}$/.test(p[2])) { nonce = p[2]; link.publish(makeCommand(cfg, session, nonce, cmd)); }
        else if (p[0] === "R" && nonce) { const r = readResult(cfg, session, nonce, m); if (r !== null) done(r); }
      });
      link.publish("H|" + session);
      return await result;
    } finally {
      root.clearTimeout(timer);
      if (link) link.close();
    }
  }

  const api = { sha256, hmac, hex, unhex, text, readCode, makeCommand, readResult, run };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else root.DoorHand = api;
})(typeof globalThis !== "undefined" ? globalThis : this);
