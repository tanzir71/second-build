// Checks of the key tool:  node test_keys.mjs [reports.json]
// reports.json, when given, holds reports that another program sealed (see test/make_reports.py).
import { createECDH, createHash } from "node:crypto";
import { readFileSync } from "node:fs";
import { newKeys, fromPrivate, toFile, fromFile, advert, readReport, makeReport } from "../tools/keys.mjs";

let checks = 0, failed = 0;
const check = (ok, what) => { checks++; if (!ok) { failed++; console.log("FAILED: " + what); } };
const throws = (f) => { try { f(); return false; } catch { return true; } };

// the same key that test_find.cpp uses: the tool and the board must build the same bytes
{
  const adv = Buffer.from("b4f1c2d3e4f5061728394a5b6c7d8e9fa0b1c2d3e4f5061728394a5b", "hex");
  const { address, data } = advert(adv);
  check(address.toString("hex") === "f4f1c2d3e4f5", "address");
  check(data.toString("hex") === "1eff4c00121900061728394a5b6c7d8e9fa0b1c2d3e4f5061728394a5b0200", "message");
  check(adv.toString("base64") === "tPHC0+T1BhcoOUpbbH2On6CxwtPk9QYXKDlKWw==", "base64");
}

// a known private key gives the x coordinate that a second, plain calculation gives
{
  const priv = Buffer.from("00000000000000000000000000000000000000000000000000000001", "hex");
  const k = fromPrivate(priv);
  check(k.adv.toString("hex") === "b70e0cbd6bb4bf7f321390b94a03c1d356c21122343280d6115c1d21", "the base point of P-224");
  check(k.hashed.equals(createHash("sha256").update(k.adv).digest()), "hashed key");
}

for (let n = 0; n < 300; n++) {
  const k = newKeys();
  let ok = k.priv.length === 28 && k.adv.length === 28 && k.hashed.length === 32;
  const again = fromFile(toFile(k));
  ok = ok && again.priv.equals(k.priv) && again.adv.equals(k.adv) && again.hashed.equals(k.hashed);
  const e = createECDH("secp224r1");
  e.setPrivateKey(k.priv);
  ok = ok && e.getPublicKey().subarray(1, 29).equals(k.adv);
  const lat = (Math.random() * 180 - 90), lon = (Math.random() * 360 - 180), seen = new Date(Date.UTC(2026, 11, 1 + (n % 28), n % 24, n % 60, 7));
  const report = makeReport(k.adv, { lat, lon, accuracy: n % 200, status: n % 4, seen, extraByte: n % 2 === 1 });
  ok = ok && report.length === (n % 2 ? 89 : 88);
  const r = readReport(k, report.toString("base64"));
  ok = ok && Math.abs(r.lat - lat) < 1e-6 && Math.abs(r.lon - lon) < 1e-6 && r.accuracy === n % 200 && r.status === n % 4 && r.seen.getTime() === seen.getTime();
  const other = newKeys();
  ok = ok && throws(() => readReport(other, report));                       // another key cannot read it
  const bent = Buffer.from(report);
  bent[bent.length - 20] ^= 1;
  ok = ok && throws(() => readReport(k, bent));                             // a changed report is refused
  if (!ok) { check(false, "round " + n); break; }
}
checks++;

check(throws(() => readReport(newKeys(), Buffer.alloc(40))), "short report");
check(throws(() => fromFile("nothing here")), "file with no key");
{
  const a = newKeys(), b = newKeys();
  check(throws(() => fromFile(toFile(a).replace(/Advertisement key: \S+/, "Advertisement key: " + b.adv.toString("base64")))), "mixed-up file");
  check(/^Private key: \S+\nAdvertisement key: \S+\nHashed adv key: \S+\n$/.test(toFile(a)), "three lines");
}

// reports that a different program sealed, with a different library
if (process.argv[2]) {
  const set = JSON.parse(readFileSync(process.argv[2], "utf8"));
  let read = 0;
  for (const one of set) {
    const k = fromPrivate(Buffer.from(one.priv, "base64"));
    const okKey = k.adv.toString("base64") === one.adv && k.hashed.toString("base64") === one.hashed;
    const r = readReport(k, one.payload);
    if (okKey && Math.abs(r.lat - one.lat) < 1e-6 && Math.abs(r.lon - one.lon) < 1e-6 && r.accuracy === one.accuracy && Math.round(r.seen.getTime() / 1000) === one.seen) read++;
  }
  check(read === set.length && set.length >= 50, `reports sealed by the other program: ${read} of ${set.length} read`);
  console.log(`reports sealed by the other program: ${read} of ${set.length} read`);
}

if (failed) { console.log(`key tool: ${failed} of ${checks} checks FAILED`); process.exit(1); }
console.log(`key tool: all ${checks} checks passed`);
