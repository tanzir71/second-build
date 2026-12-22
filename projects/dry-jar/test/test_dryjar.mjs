// node test_dryjar.mjs
import assert from "node:assert/strict";
import { createRequire } from "node:module";
const D = createRequire(import.meta.url)("../app/dryjar.js");
let n = 0;
const ok = (good, what) => { n++; assert.ok(good, what); };
const near = (a, b, by, what) => ok(Math.abs(a - b) <= by, `${what}: ${a} is not within ${by} of ${b}`);
const dryBasis = (pct) => pct / (100 - pct);

// 1. The curve gives back the paper's own numbers at its four temperatures.
for (const [t, a, b] of D.CURVE) {
  const h = 0.5;                                   // at 50 % the curve is exactly A
  near(dryBasis(D.paddyMoisture(50, t)), a, 1e-9, `A at ${t} C`);
  near(dryBasis(D.paddyMoisture(80, t)), a * Math.pow(4, b), 1e-9, `curve at 80 % and ${t} C`);
}
// 2. Between two temperatures it lies between them, and outside the table it stays at the nearest end.
const at25 = D.paddyMoisture(70, 25), at20 = D.paddyMoisture(70, 20), at30 = D.paddyMoisture(70, 30);
ok(at25 < at20 && at25 > at30, "25 C lies between 20 and 30");
near(D.paddyMoisture(70, 5), at20, 1e-9, "colder than the table");
near(D.paddyMoisture(70, 60), D.paddyMoisture(70, 50), 1e-9, "hotter than the table");
// 3. Wetter air means wetter grain, all the way.
for (let h = 12; h < 96; h++) ok(D.paddyMoisture(h + 1, 30) > D.paddyMoisture(h, 30), `rises at ${h}`);
// 4. Numbers a farmer would know: around 12 to 13 % at 70 % humidity, under 12 % at the 65 % limit when warm.
near(at25, 12.6, 0.3, "70 % at 25 C");
ok(D.paddyMoisture(65, 30) < 12, "65 % at 30 C is under 12 %");
// 5. The paper's own starting grain: 0.122 kg/kg at 66.7 %. The curve says 0.134. That gap, about 1 point, is the honest error.
near(dryBasis(D.paddyMoisture(66.7, 30)), 0.122, 0.015, "paper's starting sample");

// 6. The verdict
assert.deepEqual([40, 65, 65.1, 75, 75.1, 95].map(D.verdict), ["dry", "dry", "notyet", "notyet", "wet", "wet"]); n++;

// 7. Bluetooth bytes. Sample from the keks51/lywsd03mmc-client project: 24.79 C, 33 %, 2994 mV.
const bytes = (...b) => new DataView(Uint8Array.from(b).buffer);
assert.deepEqual(D.readBytes(bytes(0xaf, 0x09, 0x21, 0xb2, 0x0b)), { t: 24.79, humidity: 33, volts: 2.994 }); n++;
assert.deepEqual(D.readBytes(bytes(0x18, 0xfc, 50)), { t: -10, humidity: 50 }); n++;       // below zero, short packet
ok(D.readBytes(bytes(0, 0)) === null, "too short");
ok(D.readBytes(bytes(0, 0, 130, 0, 0)) === null, "humidity over 100 is refused");

// 8. Settled
const min = 60000, run = (...h) => h.map((x, i) => ({ at: i * 10 * min, humidity: x }));
ok(!D.settled(run(60, 60)), "two readings are not enough");
ok(D.settled(run(58, 60, 60.5, 61)), "three within 1 over 20 minutes");
ok(!D.settled(run(50, 56, 60, 63)), "still climbing");
ok(!D.settled([{ at: 0, humidity: 60 }, { at: min, humidity: 60 }, { at: 2 * min, humidity: 60 }]), "three readings in two minutes");

// 9. Salt check
ok(D.saltCorrection(72.3) === 3, "reads 3 low");
ok(D.saltCorrection(79) === -3.7, "reads high");
ok(D.saltCorrection(60) === null, "15 off: do not trust it");
ok(D.corrected(63, 3) === 66 && D.corrected(99, 3) === 100 && D.corrected(63) === 63, "correction is added and stays in range");
ok(D.verdict(D.corrected(63, 3)) === "notyet", "a correction can change the answer");

console.log(`dry jar: ${n} checks passed`);
