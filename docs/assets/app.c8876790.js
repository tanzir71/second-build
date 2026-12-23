// Everything works without this script. It filters the projects, remembers ticks, adds up the
// shopping list, opens code in the page and keeps pages for when there is no internet.
(() => {
  const $ = (s, el = document) => el.querySelector(s), $$ = (s, el = document) => [...el.querySelectorAll(s)];
  const root = document.body.dataset.root;
  const store = (key, value) => {
    try { if (value === undefined) return JSON.parse(localStorage.getItem(key)) || []; localStorage.setItem(key, JSON.stringify(value)); } catch { return []; }
  };
  const flash = (button, text) => {
    const label = [...button.childNodes].find((n) => n.nodeType === 3 && n.textContent.trim()) || button;
    const old = label.textContent;
    label.textContent = text;
    setTimeout(() => (label.textContent = old), 2500);
  };
  const copy = async (button, text) => {
    try { await navigator.clipboard.writeText(text); flash(button, "Copied"); } catch { prompt("Copy this", text); }
  };

  // search and filters
  const search = $(".search"), q = $("#q"), cards = $$(".cards .card:not([data-tile])");
  if (search) {
    search.hidden = false;
    addEventListener("keydown", (e) => {
      if (e.key !== "/" || e.ctrlKey || e.metaKey || e.altKey || /^(INPUT|TEXTAREA|SELECT)$/.test(document.activeElement.tagName)) return;
      e.preventDefault();
      q.focus();
    });
  }
  if (cards.length) {
    const chips = $$(".chip"), tile = $("[data-tile]"), none = $(".none");
    let tag = "all";
    const show = () => {
      const words = q.value.toLowerCase().split(/\s+/).filter(Boolean), plain = tag === "all" && !words.length;
      let n = 0;
      for (const c of cards) {
        const fits = (tag === "all" || c.dataset.tags.split(" ").includes(tag)) && words.every((w) => c.dataset.text.includes(w));
        c.hidden = !fits;
        if (fits) n++;
      }
      if (tile) tile.hidden = !plain;
      none.hidden = n > 0;
      for (const c of chips) c.setAttribute("aria-pressed", String(c.dataset.filter === tag));
    };
    const pick = (t) => { tag = t; show(); };
    $(".chips").hidden = false;
    for (const c of chips) c.addEventListener("click", () => pick(c.dataset.filter));
    $("[data-clear]").addEventListener("click", () => { q.value = ""; pick("all"); });
    q.addEventListener("input", () => {
      tag = "all";
      show();
      if (q.value && $("#projects").getBoundingClientRect().top > innerHeight * 0.6) $("#projects").scrollIntoView();
    });
    search.addEventListener("submit", (e) => { e.preventDefault(); $("#projects").scrollIntoView(); });
    const fromLink = () => { if (location.hash === "#just-the-board") pick("bare"); };
    addEventListener("hashchange", fromLink);
    q.value = new URLSearchParams(location.search).get("q") || "";
    fromLink();
    show();
  }

  // the projects at the top of the home page: arrows, dots, and a slow change by itself
  const car = $("[data-car]");
  if (car) {
    // The six projects were picked by chance before the page was drawn. Here they get their numbers and their dots.
    const track = $(".track", car), slides = $$(".slide", car).filter((s) => !s.hidden), pause = $("[data-pause]", car);
    const dots = slides.map((s, i) => {
      const nth = $("[data-nth]", s), dot = document.createElement("button");
      if (nth) nth.textContent = `Project ${i + 1} of ${slides.length}. `;
      dot.type = "button";
      dot.setAttribute("aria-label", $("strong", s).textContent);
      if (!i) dot.setAttribute("aria-current", "true");
      $(".dots", car).append(dot);
      return dot;
    });
    const still = matchMedia("(prefers-reduced-motion: reduce)").matches;
    let at = 0, timer = 0, playing = false;
    const left = (i) => slides[i].offsetLeft - slides[0].offsetLeft;
    const go = (i) => track.scrollTo({ left: left((i + slides.length) % slides.length), behavior: still ? "auto" : "smooth" });
    const mark = () => {
      const x = track.scrollLeft;
      at = slides.reduce((best, s, i) => (Math.abs(left(i) - x) < Math.abs(left(best) - x) ? i : best), 0);
      dots.forEach((d, i) => (i === at ? d.setAttribute("aria-current", "true") : d.removeAttribute("aria-current")));
    };
    const play = (on) => {
      playing = on;
      clearInterval(timer);
      // It waits while you point at it or have it in focus, and while the page is in the background.
      if (on) timer = setInterval(() => { if (!document.hidden && !car.matches(":hover, :focus-within")) go(at + 1); }, 6000);
      car.dataset.playing = String(on);
      pause.setAttribute("aria-label", on ? "Stop the projects from changing" : "Let the projects change by themselves");
    };
    car.classList.add("on");
    $(".carnav", car).hidden = slides.length < 2;
    track.addEventListener("scroll", mark, { passive: true });
    track.addEventListener("touchstart", () => play(false), { passive: true });
    $("[data-prev]", car).addEventListener("click", () => { play(false); go(at - 1); });
    $("[data-next]", car).addEventListener("click", () => { play(false); go(at + 1); });
    dots.forEach((d, i) => d.addEventListener("click", () => { play(false); go(i); }));
    pause.addEventListener("click", () => play(!playing));
    play(!still && slides.length > 1);
  }

  // parts
  const list = $("#list");
  if (list) {
    const key = `parts:${list.dataset.project}`, rows = $$("[data-part]"), have = new Set(store(key));
    const core = rows.filter((r) => "counts" in r.dataset);
    const range = (a, b) => (a === b ? `$${a}` : `$${a} to $${b}`);
    const sum = (r) => ["low", "high"].map((k) => Math.round(r.reduce((s, x) => s + Number(x.dataset[k]), 0)));
    const missing = (set = rows) => set.filter((r) => !$("input", r).checked);
    const button = $("[data-copy]", list);
    const show = () => {
      const need = missing(core), got = core.length - need.length;
      $(".total", list).textContent = need.length ? range(...sum(need)) : "Nothing";
      $(".meter i", list).style.width = `${(got / core.length) * 100}%`;
      $("[data-ticked]", list).textContent = need.length ? `${got} of ${core.length} ${core.length === 1 ? "part" : "parts"} ticked. ${need.length} still to buy.` : "You have all of the main parts.";
      button.hidden = !missing().length;
    };
    for (const r of rows) {
      const box = $("input", r);
      box.checked = have.has(r.dataset.part);
      box.addEventListener("change", () => { have[box.checked ? "add" : "delete"](r.dataset.part); store(key, [...have]); show(); });
    }
    button.addEventListener("click", () => copy(button, `${list.dataset.name}, still to buy\n\n` + missing().map((r) =>
      `${$(".qty", r).textContent} x ${$("label", r).textContent} (${$(".price", r).textContent})\n${$$(".what p", r).map((p) => "   " + p.textContent).join("\n")}`).join("\n\n")));
    show();
  }

  // steps
  const steps = $(".steps");
  if (steps) {
    const key = `steps:${steps.dataset.project}`, rows = [...steps.children], done = new Set(store(key));
    const box = (r) => $("input", r), door = (r) => $("details", r), progress = $("#progress");
    const about = (m) => (m < 90 ? `About ${m} minutes` : `About ${Math.round(m / 60)} hours`);
    const show = () => {
      const left = rows.filter((r) => !box(r).checked), n = rows.length - left.length;
      const m = left.reduce((s, r) => s + Number(r.dataset.minutes), 0);
      $("[data-done]", progress).textContent = `${n} of ${rows.length} steps done`;
      $("[data-left]", progress).textContent = left.length ? `${about(m)} left` : "All done. Tell us how it went.";
      $(".meter i", progress).style.width = `${(n / rows.length) * 100}%`;
    };
    rows.forEach((r, i) => {
      box(r).checked = done.has(i + 1);
      $("[data-hint]", r).hidden = i === rows.length - 1;
      box(r).addEventListener("change", () => {
        done[box(r).checked ? "add" : "delete"](i + 1);
        store(key, [...done]);
        door(r).open = !box(r).checked;
        const next = rows.find((x) => !box(x).checked);
        if (box(r).checked && next) { door(next).open = true; next.scrollIntoView({ block: "nearest" }); }
        show();
      });
    });
    const next = rows.find((r) => !box(r).checked);
    if (done.size) rows.forEach((r) => (door(r).open = r === next));
    show();
    $(".links", progress).hidden = false;
    const all = $("[data-openall]", progress);
    all.addEventListener("click", () => {
      const open = rows.some((r) => !door(r).open);
      rows.forEach((r) => (door(r).open = open));
      all.textContent = open ? "Close all steps" : "Open all steps";
    });
    $("[data-print]", progress).addEventListener("click", () => print());
    let open;
    addEventListener("beforeprint", () => { open = rows.map((r) => door(r).open); rows.forEach((r) => (door(r).open = true)); });
    addEventListener("afterprint", () => rows.forEach((r, i) => (door(r).open = open[i])));
    // how many of the parts are ticked on the parts page
    const have = $("[data-have]");
    if (have) {
      const core = have.dataset.core.split(" "), got = store(`parts:${have.dataset.project}`).filter((id) => core.includes(id)).length;
      if (got) have.textContent = `${got} of ${core.length} ${core.length === 1 ? "part" : "parts"} ticked.`;
    }
  }

  // code
  const el = (tag, cls, text) => { const x = document.createElement(tag); if (cls) x.className = cls; if (text !== undefined) x.textContent = text; return x; };
  for (const a of $$("[data-show]")) {
    a.setAttribute("aria-expanded", "false");
    a.addEventListener("click", async (e) => {
      if (e.ctrlKey || e.metaKey || e.shiftKey) return;
      e.preventDefault();
      const row = a.parentElement, shown = row.nextElementSibling;
      if (shown && shown.classList.contains("viewer")) { shown.hidden = !shown.hidden; a.setAttribute("aria-expanded", String(!shown.hidden)); return; }
      try {
        const r = await fetch(a.href);
        if (!r.ok) throw 0;
        const text = (await r.text()).replace(/\r\n/g, "\n").replace(/\n$/, ""), lines = text.split("\n");
        const view = el("li", "viewer"), bar = el("div", "vbar"), box = el("div", "codebox"), code = el("ol", "code");
        const again = el("button", "button second", "Copy"), get = el("a", "button second", "Download");
        again.type = "button";
        again.addEventListener("click", () => copy(again, text));
        get.href = a.href;
        get.download = "";
        bar.append(el("span", "", `${lines.length} ${lines.length === 1 ? "line" : "lines"} · ${a.dataset.size}`), again, get);
        for (const line of lines) code.append(el("li", "", line));
        box.tabIndex = 0;
        box.append(code);
        view.append(bar, box);
        row.after(view);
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
