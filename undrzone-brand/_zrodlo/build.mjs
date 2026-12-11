// Builds the UNDRZONE brand kit SVGs into OUT. PNG/ICO renders are done by render.cjs.
import fs from 'node:fs';
import path from 'node:path';
import { font, word, sliced, doc } from './lib.mjs';

const OUT = process.argv[2];
const C = { bg: '#07070b', ink: '#f0f0f5', purple: '#8b5cf6', deep: '#6c3bff', tile: '#15151f' };
const U = font('unbounded/files/unbounded-latin-900-normal.woff');
const CUT = 0.667, GAP = 0.07, DROP = 0.06;     // the "ground line": lower third of the letters goes under
const mk = d => fs.mkdirSync(path.join(OUT, d), { recursive: true });
const put = (f, s) => fs.writeFileSync(path.join(OUT, f), s);
['logo', 'favicon', 'social'].forEach(mk);

const pad = 0;
const wm = (top, bottom, id) => {
  const s = sliced(word(U, 'UNDRZONE', 100, 0.01), { top, bottom, cut: CUT, gap: GAP, drop: DROP, id, ox: pad, oy: pad });
  return doc(s.W + pad * 2, s.H + pad * 2, s.svg);
};
put('logo/undrzone-logo.svg', wm(C.ink, C.purple, 'uz'));          // on dark backgrounds
put('logo/undrzone-logo-light.svg', wm(C.bg, C.deep, 'uz'));       // on light backgrounds
put('logo/undrzone-logo-white.svg', wm('#ffffff', '#ffffff', 'uz'));
put('logo/undrzone-logo-black.svg', wm('#000000', '#000000', 'uz'));

// Stacked: UNDR above, ZONE below the ground (for square spots: avatars, stickers, posters)
{
  const a = word(U, 'UNDR', 100, 0.01), z = word(U, 'ZONE', 100, 0.01);
  const aw = a.bb.x2 - a.bb.x1, zw = z.bb.x2 - z.bb.x1, W = Math.max(aw, zw);
  const ah = a.bb.y2 - a.bb.y1, gap = a.cap * 0.22;
  const top = `<path transform="translate(${(W - aw) / 2 - a.bb.x1} ${-a.bb.y1})" d="${a.d}" fill="VAR1"/>`;
  const bot = `<path transform="translate(${(W - zw) / 2 - z.bb.x1} ${ah + gap - z.bb.y1})" d="${z.d}" fill="VAR2"/>`;
  const H = ah + gap + (z.bb.y2 - z.bb.y1);
  const sv = (c1, c2) => doc(W, H, (top + bot).replace('VAR1', c1).replace('VAR2', c2));
  put('logo/undrzone-stacked.svg', sv(C.ink, C.purple));
  put('logo/undrzone-stacked-light.svg', sv(C.bg, C.deep));
}

// Mark: the U crossing the horizon. Above: light U on night. Below: night U on purple ground.
function horizon({ text, W, H, size, cy, rx = 0, id, fieldTop = C.bg, fieldBottom = C.purple, inkTop = C.ink, inkBottom = C.bg }) {
  const w = word(U, text, size, 0.01);
  const bw = w.bb.x2 - w.bb.x1, bh = w.bb.y2 - w.bb.y1;
  const ox = (W - bw) / 2, oy = cy - bh / 2;
  const cutY = oy + bh * CUT;
  const t = `translate(${(ox - w.bb.x1).toFixed(2)} ${(oy - w.bb.y1).toFixed(2)})`;
  return {
    cutY, svg: `<defs><clipPath id="${id}a"><rect width="${W}" height="${H}" rx="${rx}"/></clipPath>` +
      `<clipPath id="${id}t"><rect width="${W}" height="${cutY.toFixed(2)}"/></clipPath>` +
      `<clipPath id="${id}b"><rect y="${cutY.toFixed(2)}" width="${W}" height="${H}"/></clipPath></defs>` +
      `<g clip-path="url(#${id}a)"><rect width="${W}" height="${H}" fill="${fieldTop}"/>` +
      `<rect y="${cutY.toFixed(2)}" width="${W}" height="${H}" fill="${fieldBottom}"/>` +
      `<g clip-path="url(#${id}t)"><path transform="${t}" d="${w.d}" fill="${inkTop}"/></g>` +
      `<g clip-path="url(#${id}b)"><path transform="${t}" d="${w.d}" fill="${inkBottom}"/></g></g>`
  };
}
const markSize = (S, k) => { const w = word(U, 'U', 100); return 100 * k * S / Math.max(w.bb.x2 - w.bb.x1, w.bb.y2 - w.bb.y1); };
const mark = (S, rx, k = 0.56, id = 'm') => doc(S, S, horizon({ text: 'U', W: S, H: S, size: markSize(S, k), cy: S / 2, rx, id }).svg);
put('logo/undrzone-mark.svg', mark(512, 112));
put('favicon/favicon.svg', mark(64, 14, 0.7));
put('favicon/_square-512.svg', mark(512, 0, 0.56, 's'));       // full bleed: apple-touch-icon, PWA, avatars
put('favicon/_maskable-512.svg', mark(512, 0, 0.42, 'k'));     // icon inside the maskable safe zone
put('favicon/_square-180.svg', mark(180, 0, 0.56, 'q'));
put('favicon/_tab-48.svg', mark(48, 10, 0.7, 't'));

// Social share image 1200x630: the whole wordmark crossing the horizon, domain on the purple ground.
{
  const W = 1200, H = 630;
  const h = horizon({ text: 'UNDRZONE', W, H, size: 124, cy: 330, id: 'o' });
  const t = word(font('unbounded/files/unbounded-latin-600-normal.woff'), 'undrzone.com', 30, 0.01);
  const dom = `<path transform="translate(${W - 64 - t.bb.x2} ${H - 56})" d="${t.d}" fill="${C.bg}"/>`;
  put('social/_og-image.svg', doc(W, H, h.svg + dom));
}
put('social/_avatar-1080.svg', mark(1080, 0, 0.56, 'v'));

console.log('svg ok');
