// Everything works without this script. It remembers ticks, adds up the shopping list,
// opens code in the page and keeps pages for when there is no internet.
(() => {
  const $ = (s, el = document) => el.querySelector(s), $$ = (s, el = document) => [...el.querySelectorAll(s)];
  const root = document.body.dataset.root;
  const store = (key, value) => {
    try { if (value === undefined) return JSON.parse(localStorage.getItem(key)) || []; localStorage.setItem(key, JSON.stringify(value)); } catch { return []; }
  };
  const flash = (button, text) => { const old = button.textContent; button.textContent = text; setTimeout(() => (button.textContent = old), 2500); };

  // parts
  const list = $("#list");
  if (list) {
    const key = `parts:${list.dataset.project}`, rows = $$("[data-part]"), have = new Set(store(key));
    const range = (a, b) => (a === b ? `$${a}` : `$${a} to $${b}`);
    const sum = (r) => ["low", "high"].map((k) => Math.round(r.reduce((s, x) => s + Number(x.dataset[k]), 0)));
    const missing = () => rows.filter((r) => !$("input", r).checked);
    const show = () => {
      const need = missing().filter((r) => "counts" in r.dataset);
      $(".total", list).textContent = need.length ? `${need.length} ${need.length === 1 ? "part" : "parts"}, ${range(...sum(need))}` : "You have all of it";
      const copy = $("[data-copy]", list);
      copy.hidden = !missing().length;
    };
    for (const r of rows) {
      const box = $("input", r);
      box.checked = have.has(r.dataset.part);
      box.addEventListener("change", () => { have[box.checked ? "add" : "delete"](r.dataset.part); store(key, [...have]); show(); });
    }
    $("[data-copy]", list).addEventListener("click", async (e) => {
      const text = `${list.dataset.name}, still to buy\n\n` + missing().map((r) => `${$(".qty", r).textContent} x ${$("label", r).textContent} (${$(".price", r).textContent})\n${$$(".what p", r).map((p) => "   " + p.textContent).join("\n")}`).join("\n\n");
      try { await navigator.clipboard.writeText(text); flash(e.target, "Copied"); } catch { prompt("Copy this list", text); }
    });
    show();
  }

  // steps
  const steps = $(".steps");
  if (steps) {
    const key = `steps:${steps.dataset.project}`, rows = [...steps.children], done = new Set(store(key));
    const box = (r) => $("input", r), door = (r) => $("details", r);
    const show = () => {
      const left = rows.filter((r) => !box(r).checked), n = rows.length - left.length;
      if (!n) return void ($("#progress h2").textContent = `${rows.length} steps`);
      const m = left.reduce((s, r) => s + Number(r.dataset.minutes), 0);
      $("#progress h2").textContent = `${n} of ${rows.length} steps done`;
      $("#progress p").textContent = !left.length ? "All done." : `${m < 90 ? `About ${m} minutes` : `About ${Math.round(m / 60)} hours`} left. Ticks stay on this device.`;
    };
    rows.forEach((r, i) => {
      box(r).checked = done.has(i + 1);
      box(r).addEventListener("change", () => {
        done[box(r).checked ? "add" : "delete"](i + 1);
        store(key, [...done]);
        door(r).open = !box(r).checked;
        const next = rows.find((x) => !box(x).checked);
        if (box(r).checked && next) door(next).open = true;
        show();
      });
    });
    const next = rows.find((r) => !box(r).checked);
    if (done.size) rows.forEach((r) => (door(r).open = r === next));
    show();
    let open;
    addEventListener("beforeprint", () => { open = rows.map((r) => door(r).open); rows.forEach((r) => (door(r).open = true)); });
    addEventListener("afterprint", () => rows.forEach((r, i) => (door(r).open = open[i])));
  }

  // code
  for (const a of $$("[data-show]")) {
    a.setAttribute("aria-expanded", "false");
    a.addEventListener("click", async (e) => {
      if (e.ctrlKey || e.metaKey || e.shiftKey) return;
      e.preventDefault();
      const shown = a.nextElementSibling;
      if (shown) { shown.hidden = !shown.hidden; a.setAttribute("aria-expanded", String(!shown.hidden)); return; }
      try {
        const r = await fetch(a.href);
        if (!r.ok) throw 0;
        const pre = document.createElement("pre");
        pre.tabIndex = 0;
        pre.textContent = await r.text();
        a.after(pre);
        a.setAttribute("aria-expanded", "true");
      } catch { location.href = a.href; }
    });
  }

  // pages without internet
  if ("serviceWorker" in navigator && isSecureContext) {
    navigator.serviceWorker.register(`${root}sw.js`).catch(() => {});
    const part = $("#offline");
    if (part && "caches" in window) {
      part.hidden = false;
      $("[data-keep]", part).addEventListener("click", async (e) => {
        const button = e.target;
        button.disabled = true;
        try {
          const cache = await caches.open("second-build");
          for (const page of part.dataset.pages.split(" ")) {
            const url = new URL(page, location.href), r = await fetch(url);
            if (!r.ok) throw 0;
            const html = await r.clone().text();
            await cache.put(url, r);
            const doc = new DOMParser().parseFromString(html, "text/html");
            const need = [...doc.querySelectorAll("img, [data-show], link[rel=stylesheet], script[src]")].flatMap((x) =>
              (x.getAttribute("srcset") || x.getAttribute("href") || x.getAttribute("src")).split(", ").map((s) => new URL(s.split(" ")[0], url).href));
            await cache.addAll([...new Set(need)]);
          }
          button.textContent = "Kept on this device";
        } catch { button.disabled = false; flash(button, "That did not work. Try again"); }
      });
    }
  }
})();
