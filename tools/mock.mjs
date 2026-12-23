// A pretend board, to try a project's phone page on a computer with no board.
//   node tools/mock.mjs          then open http://localhost:8047 and pick a project
// It serves projects/<name>/page/index.html and answers "api/state" from projects/<name>/test/state.json.
// In that file "NOW" stands for the time now, in seconds, and "NOW-3600" for an hour ago.
// Anything the page sends is answered with yes and forgotten. A page that asks for more with a POST, say to
// "api/mine", gets projects/<name>/test/api_mine.json when that file is there.
import { createServer } from "node:http";
import { existsSync, readdirSync, readFileSync } from "node:fs";

const port = Number(process.argv[2]) || 8047;
const root = new URL("../projects/", import.meta.url);
const has = (slug) => /^[a-z0-9-]+$/.test(slug) && existsSync(new URL(`${slug}/page/index.html`, root)) && existsSync(new URL(`${slug}/test/state.json`, root));
const send = (res, code, type, body) => { res.writeHead(code, { "content-type": type, "cache-control": "no-store" }); res.end(body); };

createServer((req, res) => {
  const [, slug = "", ...rest] = new URL(req.url, "http://x").pathname.split("/");
  const path = rest.join("/");
  if (!slug) {
    const list = readdirSync(root).filter(has).map((s) => `<li><a href="${s}/">${s}</a></li>`).join("");
    return send(res, 200, "text/html; charset=utf-8", `<!doctype html><meta name="viewport" content="width=device-width"><title>Pretend boards</title><h1>Pretend boards</h1><ul>${list}</ul>`);
  }
  if (!has(slug)) return send(res, 404, "text/plain", "No such project, or it has no page.");
  if (req.method === "POST") {
    // A page that asks for more than the state gets test/<path, with _ for />.json, when there is such a file.
    const more = new URL(`${slug}/test/${path.replace(/\//g, "_")}.json`, root);
    if (/^[a-z/]+$/.test(path) && existsSync(more)) return send(res, 200, "application/json", readFileSync(more));
    return send(res, 200, "text/plain", "The pretend board says yes. Nothing was saved.");
  }
  if (path === "") return send(res, 200, "text/html; charset=utf-8", readFileSync(new URL(`${slug}/page/index.html`, root)));
  if (path === "api/state") {
    const now = Math.floor(Date.now() / 1000);
    return send(res, 200, "application/json", readFileSync(new URL(`${slug}/test/state.json`, root), "utf8").replace(/"NOW([+-]\d+)?"/g, (_, d) => String(now + Number(d || 0))));
  }
  send(res, 404, "text/plain", "The pretend board has nothing there.");
}).listen(port, "127.0.0.1", () => console.log(`Pretend boards: http://localhost:${port}`));
