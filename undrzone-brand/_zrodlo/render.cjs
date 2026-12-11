const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const _p = require('png-to-ico'); const pngToIco = _p.default || _p.imagesToIco || _p;
const OUT = process.argv[2];
const jobs = [
  ['favicon/_tab-48.svg', 'favicon/favicon-48.png', 48, 48],
  ['favicon/favicon.svg', 'favicon/favicon-32.png', 32, 32],
  ['favicon/favicon.svg', 'favicon/favicon-16.png', 16, 16],
  ['favicon/_square-180.svg', 'favicon/apple-touch-icon.png', 180, 180],
  ['favicon/_square-512.svg', 'favicon/icon-192.png', 192, 192],
  ['favicon/_square-512.svg', 'favicon/icon-512.png', 512, 512],
  ['favicon/_maskable-512.svg', 'favicon/icon-maskable-512.png', 512, 512],
  ['social/_og-image.svg', 'social/og-image.png', 1200, 630],
  ['social/_avatar-1080.svg', 'social/avatar-1080.png', 1080, 1080],
  ['logo/undrzone-logo.svg', 'logo/undrzone-logo@2x.png', 0, 120],
  ['logo/undrzone-logo-light.svg', 'logo/undrzone-logo-light@2x.png', 0, 120],
];
(async () => {
  const b = await chromium.launch();
  for (const [src, dst, w0, h] of jobs) {
    const svg = fs.readFileSync(path.join(OUT, src), 'utf8');
    const [, vw, vh] = svg.match(/viewBox="0 0 ([\d.]+) ([\d.]+)"/);
    const w = w0 || Math.round(h * vw / vh);
    const p = await b.newPage({ viewport: { width: w, height: h }, deviceScaleFactor: 1 });
    await p.setContent(`<style>html,body{margin:0;background:transparent}svg{display:block;width:${w}px;height:${h}px}</style>${svg}`);
    await p.screenshot({ path: path.join(OUT, dst), omitBackground: true });
    await p.close();
  }
  await b.close();
  const ico = await pngToIco(['16', '32', '48'].map(s => path.join(OUT, `favicon/favicon-${s}.png`)));
  fs.writeFileSync(path.join(OUT, 'favicon/favicon.ico'), ico);
  for (const f of ['favicon/_tab-48.svg', 'favicon/_square-180.svg', 'favicon/_square-512.svg', 'favicon/_maskable-512.svg', 'social/_og-image.svg', 'social/_avatar-1080.svg', 'favicon/favicon-16.png', 'favicon/favicon-48.png'])
    fs.unlinkSync(path.join(OUT, f));
  console.log('png ok');
})();
