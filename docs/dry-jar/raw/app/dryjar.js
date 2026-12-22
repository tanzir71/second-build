// Dry Jar: the sums behind the page. Works in a browser and in Node (for the tests).
(function (root, make) {
  if (typeof module === "object" && module.exports) module.exports = make();
  else root.DryJar = make();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  // Paddy that is drying, measured at four temperatures (Mousa and others, 2012, table 3, Oswin curve):
  //   water per kg of dry grain = A * (h / (1 - h)) ^ B     with h = humidity / 100
  const CURVE = [[20, 0.118, 0.271], [30, 0.108, 0.307], [40, 0.096, 0.352], [50, 0.087, 0.335]];
  const DRY = 65;      // % humidity in the closed jar. Below this, mould does not grow (UC Davis DryCard).
  const WET = 75;
  const SALT = 75.3;   // what wet table salt holds a closed jar at, near 25 °C (Greenspan, 1977)

  function constants(t) {
    const c = Math.min(50, Math.max(20, t));
    let i = 0;
    while (i < CURVE.length - 2 && c > CURVE[i + 1][0]) i++;
    const [t0, a0, b0] = CURVE[i], [t1, a1, b1] = CURVE[i + 1], f = (c - t0) / (t1 - t0);
    return [a0 + (a1 - a0) * f, b0 + (b1 - b0) * f];
  }

  // About how much of the paddy's weight is water, in percent ("wet basis", as traders say it).
  function paddyMoisture(humidity, t) {
    const h = Math.min(0.97, Math.max(0.11, humidity / 100)), [a, b] = constants(t);
    const dry = a * Math.pow(h / (1 - h), b);
    return 100 * dry / (1 + dry);
  }

  function verdict(humidity) {
    return humidity <= DRY ? "dry" : humidity <= WET ? "notyet" : "wet";
  }

  // What the thermometer sends over Bluetooth: temperature x 100 (2 bytes), humidity (1 byte), battery in mV (2 bytes).
  function readBytes(view) {
    if (!view || view.byteLength < 3) return null;
    const out = { t: view.getInt16(0, true) / 100, humidity: view.getUint8(2) };
    if (view.byteLength >= 5) out.volts = view.getUint16(3, true) / 1000;
    return out.humidity > 100 || out.t < -40 || out.t > 85 ? null : out;
  }

  // Settled: the last three or more readings stay within 1 %, and they cover 20 minutes or more.
  function settled(readings) {
    let i = readings.length - 1, low = Infinity, high = -Infinity;
    for (; i >= 0; i--) {
      const h = readings[i].humidity;
      if (Math.max(high, h) - Math.min(low, h) > 1) break;
      low = Math.min(low, h); high = Math.max(high, h);
    }
    const first = i + 1, n = readings.length - first;
    return n >= 3 && readings[readings.length - 1].at - readings[first].at >= 20 * 60000;
  }

  // The salt check gives one number to add to every later reading. More than 10 off means: do not trust this thermometer.
  function saltCorrection(shown) {
    const add = SALT - shown;
    return Math.abs(add) > 10 ? null : Math.round(add * 10) / 10;
  }
  function corrected(humidity, add) {
    return Math.min(100, Math.max(0, humidity + (add || 0)));
  }

  return { CURVE, DRY, WET, SALT, constants, paddyMoisture, verdict, readBytes, settled, saltCorrection, corrected,
           SERVICE: "ebe0ccb0-7a0a-4b0c-8a1a-6ff2997da3a6", READING: "ebe0ccc1-7a0a-4b0c-8a1a-6ff2997da3a6" };
});
