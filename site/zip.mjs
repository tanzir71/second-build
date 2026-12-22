// A small zip writer, so that the site needs no packages. Same input gives the same bytes.
import { deflateRawSync, crc32 as nodeCrc } from "node:zlib";

const TABLE = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
const crc = nodeCrc || ((buf) => { let c = ~0; for (const b of buf) c = TABLE[(c ^ b) & 255] ^ (c >>> 8); return ~c >>> 0; });

export function zip(entries, day) {
  const [y, m, d] = day.split("-").map(Number);
  const date = ((y - 1980) << 9) | (m << 5) | d;
  const parts = [], index = [];
  let offset = 0;
  for (const [name, content] of entries) {
    const data = Buffer.from(content), file = Buffer.from(name), small = deflateRawSync(data, { level: 9 });
    const head = Buffer.alloc(26);
    head.writeUInt16LE(20, 0);          // version needed
    head.writeUInt16LE(0x0800, 2);      // names are UTF-8
    head.writeUInt16LE(8, 4);           // deflate
    head.writeUInt16LE(0, 6);
    head.writeUInt16LE(date, 8);
    head.writeUInt32LE(crc(data), 10);
    head.writeUInt32LE(small.length, 14);
    head.writeUInt32LE(data.length, 18);
    head.writeUInt16LE(file.length, 22);
    parts.push(Buffer.from("PK\x03\x04"), head, file, small);
    const tail = Buffer.alloc(14);
    tail.writeUInt32LE(offset, 10);
    index.push(Buffer.from("PK\x01\x02"), Buffer.from([20, 0]), head, tail, file);
    offset += 30 + file.length + small.length;
  }
  const dir = Buffer.concat(index), end = Buffer.alloc(18);
  end.writeUInt16LE(entries.length, 4);
  end.writeUInt16LE(entries.length, 6);
  end.writeUInt32LE(dir.length, 8);
  end.writeUInt32LE(offset, 12);
  return Buffer.concat([...parts, dir, Buffer.from("PK\x05\x06"), end]);
}
