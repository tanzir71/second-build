#!/usr/bin/env node
// The key tool of Find Tag. It needs Node 18 or newer and nothing else.
//
//   node keys.mjs new [name]           makes a key pair and writes name.keys (the default name is tag)
//   node keys.mjs show name.keys       shows what to type into the board, and what the tag will send
//   node keys.mjs read name.keys PAYLOAD [PAYLOAD…]
//                                      decrypts location reports that you fetched with another tool
//
// The .keys file holds the private key. Whoever has it can read where the tag was. Keep it to yourself.
import { createECDH, createHash, createDecipheriv, createCipheriv, randomBytes } from "node:crypto";
import { readFileSync, writeFileSync, existsSync } from "node:fs";
import { pathToFileURL } from "node:url";

const CURVE = "secp224r1";
const sha256 = (b) => createHash("sha256").update(b).digest();

// A fresh key pair. The advertisement key is the x coordinate of the public point, 28 bytes.
export function newKeys() {
  for (;;) {
    const e = createECDH(CURVE);
    e.generateKeys();
    const priv = e.getPrivateKey(), pub = e.getPublicKey();
    if (priv.length !== 28) continue;                      // a leading zero byte was dropped: make another
    return fromPrivate(priv);
  }
}

export function fromPrivate(priv) {
  if (priv.length !== 28) throw new Error("A private key is 28 bytes.");
  const e = createECDH(CURVE);
  e.setPrivateKey(priv);
  const adv = e.getPublicKey().subarray(1, 29);
  return { priv: Buffer.from(priv), adv: Buffer.from(adv), hashed: sha256(adv) };
}

// The same three lines that the open tool FindMy.py writes, so its files and ours can be swapped.
export const toFile = (k) => `Private key: ${k.priv.toString("base64")}\nAdvertisement key: ${k.adv.toString("base64")}\nHashed adv key: ${k.hashed.toString("base64")}\n`;

export function fromFile(text) {
  const line = /^Private key:\s*(\S+)\s*$/m.exec(text);
  if (!line) throw new Error("No line that starts with \"Private key:\" in that file.");
  const k = fromPrivate(Buffer.from(line[1], "base64"));
  const adv = /^Advertisement key:\s*(\S+)\s*$/m.exec(text);
  if (adv && !Buffer.from(adv[1], "base64").equals(k.adv)) throw new Error("The advertisement key in that file does not belong to its private key.");
  return k;
}

// What the board sends, and from which Bluetooth address. The board builds the same bytes itself.
export function advert(adv) {
  const address = Buffer.from(adv.subarray(0, 6));
  address[0] |= 0xc0;
  const data = Buffer.concat([Buffer.from([0x1e, 0xff, 0x4c, 0x00, 0x12, 0x19, 0x00]), adv.subarray(6, 28), Buffer.from([adv[0] >> 6, 0x00])]);
  return { address, data };
}

// One location report as Apple hands it out: base64 of 88 bytes, or 89 in the newer form.
export function readReport(k, payload) {
  let d = Buffer.isBuffer(payload) ? payload : Buffer.from(payload, "base64");
  if (d.length === 89) d = Buffer.concat([d.subarray(0, 4), d.subarray(5)]);
  if (d.length !== 88) throw new Error("A report is 88 or 89 bytes. This one is " + d.length + ".");
  const seen = new Date((d.readUInt32BE(0) + 978307200) * 1000);          // counted from the start of 2001
  const point = d.subarray(5, 62), sealed = d.subarray(62, 72), tag = d.subarray(72, 88);
  if (point[0] !== 4) throw new Error("The report does not hold a key in the form we know.");
  const e = createECDH(CURVE);
  e.setPrivateKey(k.priv);
  let shared = e.computeSecret(point);
  if (shared.length < 28) shared = Buffer.concat([Buffer.alloc(28 - shared.length), shared]);
  const mixed = sha256(Buffer.concat([shared, Buffer.from([0, 0, 0, 1]), point]));
  const open = createDecipheriv("aes-128-gcm", mixed.subarray(0, 16), mixed.subarray(16, 32));
  open.setAuthTag(tag);
  let plain;
  try { plain = Buffer.concat([open.update(sealed), open.final()]); }
  catch { throw new Error("This report was not made for this key, or it is damaged."); }
  return { seen, lat: plain.readInt32BE(0) / 1e7, lon: plain.readInt32BE(4) / 1e7, accuracy: plain[8], status: plain[9], confidence: d[4] };
}

// Makes a report the way a passing phone does. Only the checks use it.
export function makeReport(adv, { lat, lon, accuracy = 30, status = 0, seen = new Date(), confidence = 2, extraByte = false }) {
  const eph = createECDH(CURVE);
  eph.generateKeys();
  // the full public point of the tag is needed: try both signs of y and keep the one on the curve
  const p = (1n << 224n) - (1n << 96n) + 1n, b = 0xb4050a850c04b3abf54132565044b0b7d7bfd8ba270b39432355ffb4n;
  const x = BigInt("0x" + adv.toString("hex"));
  const pow = (g, e) => { let r = 1n; g %= p; for (; e; e >>= 1n, g = g * g % p) if (e & 1n) r = r * g % p; return r; };
  const rhs = ((x * x % p * x - 3n * x + b) % p + p) % p;
  // p is 1 mod 4, so the square root takes the long way (Tonelli and Shanks)
  let q = p - 1n, s = 0n;
  while (!(q & 1n)) { q >>= 1n; s++; }
  let z = 2n;
  while (pow(z, (p - 1n) / 2n) !== p - 1n) z++;
  let m = s, c = pow(z, q), t = pow(rhs, q), y = pow(rhs, (q + 1n) / 2n);
  while (t !== 1n) {
    let i = 0n, tt = t;
    while (tt !== 1n) { tt = tt * tt % p; i++; if (i === m) throw new Error("That advertisement key is not a point on the curve."); }
    const bb = pow(c, 1n << (m - i - 1n));
    m = i; c = bb * bb % p; t = t * c % p; y = y * bb % p;
  }
  const point = Buffer.from("04" + x.toString(16).padStart(56, "0") + y.toString(16).padStart(56, "0"), "hex");
  let shared = eph.computeSecret(point);
  if (shared.length < 28) shared = Buffer.concat([Buffer.alloc(28 - shared.length), shared]);
  const ephPoint = eph.getPublicKey();
  const mixed = sha256(Buffer.concat([shared, Buffer.from([0, 0, 0, 1]), ephPoint]));
  const plain = Buffer.alloc(10);
  plain.writeInt32BE(Math.round(lat * 1e7), 0);
  plain.writeInt32BE(Math.round(lon * 1e7), 4);
  plain[8] = accuracy; plain[9] = status;
  const seal = createCipheriv("aes-128-gcm", mixed.subarray(0, 16), mixed.subarray(16, 32));
  const sealed = Buffer.concat([seal.update(plain), seal.final()]);
  const head = Buffer.alloc(5);
  head.writeUInt32BE(Math.floor(seen.getTime() / 1000) - 978307200, 0);
  head[4] = confidence;
  const parts = extraByte ? [head.subarray(0, 4), Buffer.from([0]), head.subarray(4)] : [head];
  return Buffer.concat([...parts, ephPoint, sealed, seal.getAuthTag()]);
}

function main(argv) {
  const [cmd, a, ...rest] = argv;
  if (cmd === "new") {
    const file = (a || "tag").replace(/\.keys$/, "") + ".keys";
    if (existsSync(file)) throw new Error(file + " is already there. Pick another name, so that the old key is not lost.");
    const k = newKeys();
    writeFileSync(file, toFile(k), { mode: 0o600 });
    console.log(`Written: ${file}\nKeep this file to yourself. Whoever has it can read where the tag was.\n`);
    show(k);
  } else if (cmd === "show" && a) {
    show(fromFile(readFileSync(a, "utf8")));
  } else if (cmd === "read" && a && rest.length) {
    const k = fromFile(readFileSync(a, "utf8"));
    for (const payload of rest) {
      try {
        const r = readReport(k, payload);
        console.log(`${r.seen.toISOString()}  ${r.lat.toFixed(6)}, ${r.lon.toFixed(6)}  within about ${r.accuracy} m  https://www.openstreetmap.org/?mlat=${r.lat.toFixed(6)}&mlon=${r.lon.toFixed(6)}#map=17/${r.lat.toFixed(6)}/${r.lon.toFixed(6)}`);
      } catch (e) { console.log("Not read: " + e.message); }
    }
  } else {
    console.log("node keys.mjs new [name]\nnode keys.mjs show name.keys\nnode keys.mjs read name.keys PAYLOAD [PAYLOAD…]");
  }
}

function show(k) {
  const { address, data } = advert(k.adv);
  console.log(`Type this into the board's Serial Monitor:\n\n  key ${k.adv.toString("base64")}\n`);
  console.log(`The tag will send from the Bluetooth address ${[...address].map((v) => v.toString(16).padStart(2, "0")).join(":")}`);
  console.log(`and its message will be ${data.toString("hex")}`);
  console.log(`\nA tool that fetches reports asks for the hashed key:  ${k.hashed.toString("base64")}`);
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  try { main(process.argv.slice(2)); } catch (e) { console.error(e.message); process.exit(1); }
}
