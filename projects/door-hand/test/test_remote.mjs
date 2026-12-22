// node test_remote.mjs <path to the compiled test_protocol>
// 1. the phone's SHA-256 and HMAC against Node's own
// 2. phone code against the lock code, over a pipe
// 3. the same through a real MQTT server, if mosquitto is installed
import { spawn, spawnSync } from "node:child_process";
import { createHash, createHmac, randomBytes } from "node:crypto";
import { createRequire } from "node:module";
import { mkdtempSync, writeFileSync } from "node:fs";
import { createInterface } from "node:readline";
import { tmpdir } from "node:os";
import assert from "node:assert/strict";
const D = createRequire(import.meta.url)("../remote/doorhand.js");

for (let i = 0; i < 300; i++) {
  const m = randomBytes(i), k = randomBytes(i % 90);
  assert.equal(D.hex(D.sha256(m)), createHash("sha256").update(m).digest("hex"));
  assert.equal(D.hex(D.hmac(k, m)), createHmac("sha256", k).update(m).digest("hex"));
}
console.log("phone crypto matches on 300 random messages");

const lock = spawn(process.argv[2], ["serve"], { stdio: ["pipe", "pipe", "inherit"] });
const waiting = [];
createInterface({ input: lock.stdout }).on("line", (l) => waiting.shift()?.(l));
const ask = (m) => new Promise((r) => { waiting.push(r); lock.stdin.write(m + "\n"); });

const cfg = D.readCode("DH1|a1b2c3d4e5f6|0|000102030405060708090a0b0c0d0e0f|ws://127.0.0.1:18083|phone|secret|with|bars");
assert.equal(cfg.pass, "secret|with|bars");
assert.equal(D.readCode("DH1|x"), null);

async function pipe(c, cmd) {
  const n = (await ask("H|deadbeef")).split("|")[2];
  const r = await ask(D.makeCommand(c, "deadbeef", n, cmd));
  return r === "" ? "silence" : D.readResult(c, "deadbeef", n, r);
}
assert.equal(await pipe(cfg, "lock"), "ok locked closed");
assert.equal(await pipe(cfg, "state"), "ok locked closed");
assert.equal(await pipe(cfg, "unlock"), "ok unlocked closed");
assert.equal(await pipe(cfg, "dance"), "err unknown");
assert.equal(await pipe({ ...cfg, key: "ff".repeat(16) }, "unlock"), "silence");
{
  const n = (await ask("H|deadbeef")).split("|")[2];
  const r = await ask(D.makeCommand(cfg, "deadbeef", n, "state"));
  assert.equal(D.readResult(cfg, "deadbeef", n, r.slice(0, -1) + (r.endsWith("0") ? "1" : "0")), null);
}
console.log("phone and lock agree over a pipe; wrong key and changed answer refused");

if (spawnSync("mosquitto", ["-h"]).error || spawnSync("mosquitto_sub", ["--help"]).error) {
  console.log("mosquitto not installed: server test skipped");
} else {
  const dir = mkdtempSync(tmpdir() + "/dh-");
  writeFileSync(dir + "/c", "listener 18084 127.0.0.1\nlistener 18083 127.0.0.1\nprotocol websockets\nallow_anonymous true\n");
  const srv = spawn("mosquitto", ["-c", dir + "/c"], { stdio: "ignore" });
  await new Promise((r) => setTimeout(r, 700));
  const sub = spawn("mosquitto_sub", ["-p", "18084", "-t", "doorhand/a1b2c3d4e5f6/in"]);
  createInterface({ input: sub.stdout }).on("line", async (l) => {
    const a = await ask(l);
    if (a) spawn("mosquitto_pub", ["-p", "18084", "-t", "doorhand/a1b2c3d4e5f6/out", "-m", a]);
  });
  await new Promise((r) => setTimeout(r, 300));
  assert.equal(await D.run(cfg, "lock", false), "ok locked closed");
  assert.equal(await D.run(cfg, "unlock", false), "ok unlocked closed");
  console.log("lock and unlock through a real message server");
  sub.kill(); srv.kill();
}
lock.kill();
