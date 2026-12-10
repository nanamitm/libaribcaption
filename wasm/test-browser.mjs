// Optional browser integration: npm install --prefix build-wasm/browser-tools playwright
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { createRequire } from 'node:module';
import { resolve, extname, sep } from 'node:path';

const directory = resolve(process.argv[2] || 'build-wasm/wasm');
if (!process.argv[3]) throw new Error('usage: node wasm/test-browser.mjs build-wasm/wasm JapaneseFont.ttf');
const require = createRequire(import.meta.url);
const { chromium } = require(require.resolve('playwright', { paths: [resolve(directory, '../browser-tools')] }));
const source = await readFile(new URL('../test/sample_data/include/sample_data.h', import.meta.url), 'utf8');
const body = source.match(/sample_data_1\[\] = \{([\s\S]*?)\};/)[1];
const payload = Buffer.from([...body.matchAll(/0x([\da-f]+)/gi)].map(m => parseInt(m[1], 16)));
const server = createServer(async (request, response) => {
  try {
    const path = resolve(directory, '.' + new URL(request.url, 'http://localhost').pathname);
    if (!path.startsWith(directory + sep)) { response.writeHead(403).end(); return; }
    const data = await readFile(path);
    response.setHeader('Content-Type', ({ '.html': 'text/html; charset=utf-8', '.mjs': 'text/javascript',
      '.wasm': 'application/wasm' })[extname(path)] || 'application/octet-stream');
    response.end(data);
  } catch { response.writeHead(404).end(); }
});
await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
let browser;
try {
  browser = await chromium.launch({ headless: true, ...(process.platform === 'win32' ? { channel: 'msedge' } : {}) });
  const page = await browser.newPage();
  const errors = [];
  page.on('pageerror', error => errors.push(String(error)));
  await page.goto(process.env.ARIBCC_DEMO_URL || `http://127.0.0.1:${server.address().port}/demo.html`);
  await page.locator('#font').setInputFiles(process.argv[3]);
  await page.locator('#payload').setInputFiles({ name: 'caption.bin', mimeType: 'application/octet-stream', buffer: payload });
  await page.locator('#initialize').click();
  await page.waitForFunction(() => !document.getElementById('decode').disabled);
  await page.locator('#decode').click();
  await page.waitForFunction(() => document.getElementById('status').textContent.includes('"status": 2'));
  assert.ok(await page.evaluate(() => {
    const c = document.getElementById('screen');
    return c.getContext('2d').getImageData(0, 0, c.width, c.height).data.some((v, i) => i % 4 === 3 && v > 0);
  }), 'Canvas contains rendered subtitle pixels');
  await page.screenshot({ path: resolve(directory, '../browser-demo.png'), fullPage: true });
  // Exercise ES module loading and rendering inside a module Worker too.
  const workerResult = await page.evaluate(async payload => {
    const fontFile = document.getElementById('font').files[0];
    const font = new Uint8Array(await fontFile.arrayBuffer());
    const moduleURL = new URL('./aribcaption.mjs', location.href).href;
    const script = `import { createCaptionEngine } from ${JSON.stringify(moduleURL)};
      onmessage = async ({data}) => {
        try {
          const engine = await createCaptionEngine({fonts:[data.font]});
          const decoded = engine.decode(new Uint8Array(data.payload), 0);
          const image = engine.render(0, 960, 540);
          engine.destroy();
          postMessage({status:decoded.status, images:image.images.length});
        } catch(error) { postMessage({error:String(error)}); }
      };`;
    const url = URL.createObjectURL(new Blob([script], { type: 'text/javascript' }));
    const worker = new Worker(url, { type: 'module' });
    try {
      return await new Promise((resolve, reject) => {
        const timer = setTimeout(() => reject(new Error('worker timeout')), 30000);
        worker.onmessage = event => { clearTimeout(timer); resolve(event.data); };
        worker.onerror = event => { clearTimeout(timer); reject(new Error(event.message)); };
        worker.postMessage({ font, payload });
      });
    } finally { worker.terminate(); URL.revokeObjectURL(url); }
  }, [...payload]);
  assert.equal(workerResult.error, undefined);
  assert.equal(workerResult.status, 2);
  assert.ok(workerResult.images > 0);
  assert.deepEqual(errors, []);
  console.log('PASS: browser demo Canvas + module Worker rendering');
} finally {
  await browser?.close();
  await new Promise(resolve => server.close(resolve));
}
