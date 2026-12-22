// Draws the wiring diagram from the "wiring" list in project.json.
// One wire per row, so no wire crosses another. Narrow enough to read on a phone.
const COLOR = { red: "#c0392f", black: "#23282b", yellow: "#c99700", blue: "#2f6fb0", green: "#2e8b57", orange: "#d06c14", purple: "#7a4fa0", white: "#ffffff" };
const esc = (s) => String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");

function wrap(s, max) {
  const lines = [];
  for (const w of s.split(" ")) {
    if (lines.length && (lines.at(-1) + " " + w).length <= max) lines[lines.length - 1] += " " + w;
    else lines.push(w);
  }
  return lines;
}

const W = 410, L = 118, R = 200, ROW = 26, LINE = 15;
const FONT = "font-family=\"'Atkinson Hyperlegible Next',sans-serif\"";

export function wiringSvg(block, title) {
  let y = 34;
  const wires = [], boxes = [], pins = [];
  for (const m of block.modules) {
    const top = y;
    y += 30;
    for (const [from, to, color, note] of m.pins) {
      const mid = y + ROW / 2 - 2;
      const stroke = COLOR[color];
      if (color === "white") wires.push(`<path d="M${L} ${mid}H${R}" stroke="#556064" stroke-width="4"/>`);
      wires.push(`<path d="M${L} ${mid}H${R}" stroke="${stroke}" stroke-width="${color === "white" ? 2 : 3}"/>`);
      for (const x of [L, R]) wires.push(`<circle cx="${x}" cy="${mid}" r="4" fill="#fff" stroke="#14191b" stroke-width="1.5"/>`);
      pins.push(`<text x="${L - 12}" y="${mid + 5}" text-anchor="end" font-size="14" fill="#14191b">${esc(from)}</text>`);
      pins.push(`<text x="${R + 12}" y="${mid + 5}" font-size="14" fill="#14191b">${esc(to)}</text>`);
      const notes = note ? wrap(note, 30) : [];
      notes.forEach((n, i) => pins.push(`<text x="${R + 12}" y="${mid + 20 + i * LINE}" font-size="12.5" fill="#556064">${esc(n)}</text>`));
      y += ROW + notes.length * LINE;
    }
    boxes.push(`<rect x="${R}" y="${top}" width="${W - R - 1}" height="${y - top + 4}" rx="6" fill="#fff" stroke="#dce2e3"/>`);
    boxes.push(`<text x="${R + 12}" y="${top + 21}" font-size="14" font-weight="600" fill="#14191b">${esc(m.name)}</text>`);
    y += 18;
  }
  const h = y - 4;
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${h}" viewBox="0 0 ${W} ${h}" fill="none" role="img" aria-label="${esc(title)}" ${FONT}>` +
    `<rect x="1" y="1" width="${L}" height="${h - 2}" rx="6" fill="#e7f0ec" stroke="#1f6b52"/>` +
    `<text x="12" y="22" font-size="14" font-weight="600" fill="#1f6b52">${esc(block.board)}</text>` +
    boxes.join("") + wires.join("") + pins.join("") + "</svg>";
}
