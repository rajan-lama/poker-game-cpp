// Draws the app icons (a white spade on the table green) into public/icons. Run: node scripts/make-icons.mjs
import { mkdirSync, writeFileSync } from 'node:fs';
import { crc32, deflateSync } from 'node:zlib';

const GREEN = [0x0b, 0x3d, 0x2e];
const WHITE = [0xf5, 0xf5, 0xf0];

const circle = (x, y, cx, cy, r) => (x - cx) ** 2 + (y - cy) ** 2 <= r * r;

/** Whether the point (in a unit square) is part of the spade. It stays inside the maskable safe zone. */
function inSpade(x, y) {
  const top = y >= 0.22 && y <= 0.54 && Math.abs(x - 0.5) <= ((y - 0.22) / 0.32) * 0.27;
  const lobes = circle(x, y, 0.37, 0.56, 0.14) || circle(x, y, 0.63, 0.56, 0.14);
  const stem = y >= 0.56 && y <= 0.76 && Math.abs(x - 0.5) <= 0.025 + ((y - 0.56) / 0.2) * 0.085;
  return top || lobes || stem;
}

function chunk(type, data) {
  const body = Buffer.concat([Buffer.from(type), data]);
  const out = Buffer.alloc(body.length + 8);
  out.writeUInt32BE(data.length, 0);
  body.copy(out, 4);
  out.writeUInt32BE(crc32(body), body.length + 4);
  return out;
}

function png(size) {
  const header = Buffer.alloc(13);
  header.writeUInt32BE(size, 0);
  header.writeUInt32BE(size, 4);
  header.set([8, 2, 0, 0, 0], 8); // 8-bit RGB
  const rows = Buffer.alloc(size * (size * 3 + 1));
  const n = 4; // samples per pixel edge, for smooth outlines
  for (let py = 0; py < size; py += 1) {
    for (let px = 0; px < size; px += 1) {
      let hits = 0;
      for (let i = 0; i < n * n; i += 1) {
        if (inSpade((px + ((i % n) + 0.5) / n) / size, (py + (Math.floor(i / n) + 0.5) / n) / size)) hits += 1;
      }
      const a = hits / (n * n);
      rows.set(GREEN.map((g, c) => Math.round(g + (WHITE[c] - g) * a)), py * (size * 3 + 1) + 1 + px * 3);
    }
  }
  return Buffer.concat([
    Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
    chunk('IHDR', header),
    chunk('IDAT', deflateSync(rows)),
    chunk('IEND', Buffer.alloc(0)),
  ]);
}

const dir = new URL('../public/icons/', import.meta.url);
mkdirSync(dir, { recursive: true });
for (const size of [180, 192, 512]) writeFileSync(new URL(`icon-${size}.png`, dir), png(size));
