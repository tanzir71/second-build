// Pages: newest version when there is internet, the kept copy when there is none or it is slow.
// Pictures, fonts, style and script have a fingerprint in their name, so the kept copy is always right.
const CACHE = "second-build", CORE = [/*CORE*/];

self.addEventListener("install", (e) => e.waitUntil(caches.open(CACHE).then((c) => c.addAll(CORE)).then(() => self.skipWaiting())));
self.addEventListener("activate", (e) => e.waitUntil(self.clients.claim()));

self.addEventListener("fetch", (e) => {
  const url = new URL(e.request.url);
  if (e.request.method !== "GET" || url.origin !== location.origin || url.pathname.endsWith(".zip")) return;
  const fixed = /\.[0-9a-f]{8}\.\w+$/.test(url.pathname);
  e.respondWith((async () => {
    const cache = await caches.open(CACHE);
    const kept = await cache.match(e.request, { ignoreSearch: true });
    if (kept && fixed) return kept;
    const fresh = fetch(e.request).then((r) => { if (r.ok) cache.put(e.request, r.clone()); return r; });
    if (!kept) return fresh;
    fresh.catch(() => {});
    return Promise.race([fresh.catch(() => kept), new Promise((done) => setTimeout(done, 4000, kept))]).then((r) => (r.ok ? r : kept));
  })());
});
