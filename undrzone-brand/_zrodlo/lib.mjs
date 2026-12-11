import fs from 'node:fs';
import { createRequire } from 'node:module';
const require = createRequire(import.meta.url);
const opentype = require('opentype.js');

const fonts = {};
export function font(name) {
  if (!fonts[name]) {
    const b = fs.readFileSync(new URL('./node_modules/@fontsource/' + name, import.meta.url));
    fonts[name] = opentype.parse(b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength));
  }
  return fonts[name];
}

// Custom straight-backed E (Unbounded's own E has a pointed spur on its stem), in font units, y up.
const customE = [[40,0],[766,0],[766,204],[290,204],[290,286],[729,286],[729,464],[290,464],[290,546],[761,546],[761,750],[40,750]];
const isUnb = f => (f._unb ??= JSON.stringify(f.names).includes('Unbounded'));
const poly = (pts, x, s) => 'M' + pts.map(([px, py]) => `${r(x + px * s)} ${r(-py * s)}`).join('L') + 'Z';

// Text -> one SVG path (baseline at y=0), with tracking in em units.
export function word(f, text, size, tracking = 0) {
  const scale = size / f.unitsPerEm;
  const glyphs = f.stringToGlyphs(text);
  let x = 0, d = '';
  glyphs.forEach((g, i) => {
    const p = g.getPath(x, 0, size);
    d += (text[i] === 'E' && isUnb(f)) ? poly(customE, x, scale) : p.toPathData(2);
    let adv = g.advanceWidth * scale;
    if (i < glyphs.length - 1) adv += f.getKerningValue(g, glyphs[i + 1]) * scale;
    x += adv + tracking * size;
  });
  const p = new opentype.Path();
  // bbox from a fresh combined path
  const bb = { x1: Infinity, y1: Infinity, x2: -Infinity, y2: -Infinity };
  x = 0;
  glyphs.forEach((g, i) => {
    const b = g.getPath(x, 0, size).getBoundingBox();
    if (b.x1 < b.x2) {
      bb.x1 = Math.min(bb.x1, b.x1); bb.y1 = Math.min(bb.y1, b.y1);
      bb.x2 = Math.max(bb.x2, b.x2); bb.y2 = Math.max(bb.y2, b.y2);
    }
    let adv = g.advanceWidth * scale;
    if (i < glyphs.length - 1) adv += f.getKerningValue(g, glyphs[i + 1]) * scale;
    x += adv + tracking * size;
  });
  const cap = (f.tables.os2.sCapHeight || f.unitsPerEm * 0.7) * scale;
  return { d, bb, cap };
}

const r = n => Math.round(n * 100) / 100;

// The UNDR ZONE idea: the word is cut by a "ground line"; what lies under it drops lower and turns purple.
// Returns inner SVG markup positioned so the artwork starts at (ox, oy), plus its width/height.
export function sliced(w, { cut = 0.56, gap = 0.075, drop = 0.06, top, bottom, id = 'u', ox = 0, oy = 0 }) {
  const { d, bb, cap } = w;
  const cutY = -cap + cap * cut;          // y of the cut (baseline = 0, cap top = -cap)
  const g = cap * gap, dr = cap * drop;
  const tx = ox - bb.x1, ty = oy - bb.y1;
  const W = bb.x2 - bb.x1, H = (bb.y2 - bb.y1) + dr;
  const svg = `<defs>
<clipPath id="${id}-t" clipPathUnits="userSpaceOnUse"><rect x="${r(bb.x1 - 10)}" y="${r(bb.y1 - 10)}" width="${r(W + 20)}" height="${r(cutY - g / 2 - bb.y1 + 10)}"/></clipPath>
<clipPath id="${id}-b" clipPathUnits="userSpaceOnUse"><rect x="${r(bb.x1 - 10)}" y="${r(cutY + g / 2)}" width="${r(W + 20)}" height="${r(bb.y2 - cutY + 20)}"/></clipPath>
</defs>
<g transform="translate(${r(tx)} ${r(ty)})">
<path d="${d}" fill="${top}" clip-path="url(#${id}-t)"/>
<g transform="translate(0 ${r(dr)})"><path d="${d}" fill="${bottom}" clip-path="url(#${id}-b)"/></g>
</g>`;
  return { svg, W, H, cutY: oy + (cutY - bb.y1) };
}

export function solid(w, { fill, ox = 0, oy = 0 }) {
  const { d, bb } = w;
  return { svg: `<path transform="translate(${r(ox - bb.x1)} ${r(oy - bb.y1)})" d="${d}" fill="${fill}"/>`, W: bb.x2 - bb.x1, H: bb.y2 - bb.y1 };
}

export const doc = (W, H, inner, bg) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${r(W)} ${r(H)}" width="${r(W)}" height="${r(H)}">${bg ? `<rect width="100%" height="100%" fill="${bg}"/>` : ''}${inner}</svg>\n`;
