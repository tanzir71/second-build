// A pretend Power Log board, so you can try the phone page with no board at all.
//   node mock_board.mjs          then open http://localhost:8046
//   node mock_board.mjs noclock  the same board just after a power cut, before it knows the time
//                                (or open http://localhost:8046/mock/noclock while it runs)
// It answers like the firmware does: GET /api/state and POST /api/clock.
import { readFileSync } from "node:fs";
import { createServer } from "node:http";

const page = new URL("../page/index.html", import.meta.url);
const started = Math.floor(Date.now() / 1000) - 3 * 3600;   // "the power came back three hours ago"
const H = 3600, D = 86400;
// [from, to, seconds the board ran in between without a clock], oldest first
const cuts = [
  [started - 9 * D - 5 * H, started - 9 * D - 4 * H, 0],
  [started - 5 * D - 2 * H, started - 5 * D - 2 * H + 1500, 0],
  [started - 3 * D - 7 * H, started - 3 * D - 3 * H, 1200],
  [started - 1 * D - 1 * H, started - 1 * D + 1 * H, 0],   // goes across the hour, and maybe across midnight
  [started - 2 * H - 600, started, 0],
];
let clock = process.argv[2] === "noclock" ? "none" : "internet";

createServer((req, res) => {
  const send = (code, type, body) => { res.writeHead(code, { "Content-Type": type, "Cache-Control": "no-store" }); res.end(body); };
  const now = Math.floor(Date.now() / 1000);
  if (req.url === "/" || req.url === "/index.html") return send(200, "text/html", readFileSync(page));
  if (req.url === "/api/state") return send(200, "application/json", JSON.stringify({ now: clock === "none" ? 0 : now, up: now - started, clock, cuts }));
  if (req.url === "/api/clock" && req.method === "POST") {
    let body = "";
    req.on("data", (d) => (body += d));
    return req.on("end", () => {
      const t = Number(new URLSearchParams(body).get("t"));
      if (clock !== "none") return send(200, "text/plain", "I already know the time.");
      if (!(t >= 1700000000) || t + 300 < cuts.at(-1)[1]) return send(400, "text/plain", "This phone's clock is behind the last time I saved. Check the phone's date and time.");
      clock = "phone";
      send(200, "text/plain", "Clock set from this phone.");
    });
  }
  // only this pretend board has it: forget the time, as a real board does when the power goes
  if (req.url === "/mock/noclock") { clock = "none"; return send(200, "text/plain", "The pretend board has no clock now."); }
  send(404, "text/plain", "Not here");
}).listen(8046, "127.0.0.1", () => console.log("Pretend board at http://localhost:8046"));
