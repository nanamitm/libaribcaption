import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';

const directory = resolve(process.argv[2] || 'build-wasm/wasm');
const { createCaptionEngine } = await import(pathToFileURL(resolve(directory, 'aribcaption.mjs')));
const wasmBinary = await readFile(resolve(directory, 'aribcaption_wasm.wasm'));
const fonts = process.argv[3] ? [new Uint8Array(await readFile(process.argv[3]))] : [];
const options = { fonts, moduleOptions: { wasmBinary } };
const fixtures = await readFile(new URL('../test/sample_data/include/sample_data.h', import.meta.url), 'utf8');
function fixture(name) {
  const body = fixtures.match(new RegExp(`${name}\\[\\] = \\{([\\s\\S]*?)\\};`))?.[1];
  assert.ok(body, `fixture ${name}`);
  return new Uint8Array([...body.matchAll(/0x([\da-f]+)/gi)].map(m => parseInt(m[1], 16)));
}
function statement(body, type = 0x80) {
  const length = body.length + 5;
  const group = [0, length >> 16, length >> 8 & 255, length & 255,
    0x1f, 0x20, body.length >> 16, body.length >> 8 & 255, body.length & 255, ...body];
  return new Uint8Array([type, 0xff, 0xf0, 4, 0, 0, group.length >> 8, group.length & 255, ...group, 0, 0]);
}
function visible(frame) {
  assert.ok(frame.status === 2 || frame.status === 3, `image status ${frame.status}`);
  assert.ok(frame.images.length);
  assert.ok(frame.images.some(i => i.rgba.some((v, n) => n % 4 === 3 && v > 0)));
  assert.ok(frame.images.some(i => i.rgba.some((v, n) => n % 4 !== 3 && v > 0)), 'foreground glyph pixels');
  for (const i of frame.images) assert.equal(i.rgba.length, i.width * i.height * 4);
}
const engine = await createCaptionEngine(options);
try {
  assert.equal(engine.decode(new Uint8Array([0]), 0).status, 0);
  assert.throws(() => engine.decode(new Uint8Array(), 0), TypeError);
  assert.throws(() => engine.decode(fixture('sample_data_1'), Infinity), TypeError);
  const first = engine.decode(fixture('sample_data_1'), 1000);
  assert.equal(first.status, 2);
  assert.ok(first.caption.text.length);
  assert.equal(first.caption.pts, 1000);
  assert.ok(first.caption.regions.length);
  const drcs = engine.decode(fixture('sample_data_drcs_1'), 2000);
  assert.equal(drcs.status, 2);
  assert.ok(drcs.caption.drcs.length);
  assert.ok(drcs.caption.drcs.some(d => d.pixels.length > 0));
  if (engine.hasRenderer) {
    assert.equal(engine.render(999, 960, 540).status, 1, 'future captions stay hidden');
    const frame = engine.render(1000, 960, 540);
    visible(frame);
    const saved = new Uint8Array(frame.images[0].rgba);
    assert.equal(engine.render(1000, 960, 540).status, 3);
    visible(engine.render(2000, 960, 540));
    visible(engine.render(2000, 1920, 1080));
    assert.deepEqual(frame.images[0].rgba, saved, 'output bytes have independent ownership');
    assert.throws(() => engine.render(0, 0, 540), RangeError);
    assert.throws(() => engine.render(0, 8192, 8192), RangeError);
    engine.flush();
    assert.equal(engine.render(0, 960, 540).status, 1);
    const japanese = engine.decode(statement([0x0c, 0x24, 0x22]), 2500);
    assert.equal(japanese.caption.text, '\u3042');
    visible(engine.render(2500, 960, 540));
    engine.flush();
    // TIME 10 * 100ms followed by CS defines a one-second caption.
    const timed = engine.decode(statement([0x0c, 0x0e, 0x41, 0x9d, 0x20, 0x4a, 0x0c]), 3000);
    assert.equal(timed.status, 2);
    assert.equal(timed.caption.duration, 1000);
    visible(engine.render(3000, 960, 540));
    assert.equal(engine.render(4000, 960, 540).status, 1, 'TIME/CS caption expires');
    engine.decode(fixture('sample_data_1'), 5000);
    visible(engine.render(5000, 960, 540));
    assert.equal(engine.decode(statement([0x0c]), 6000).status, 2);
    assert.equal(engine.render(6000, 960, 540).status, 1, 'CS clears overlay');
    engine.destroy();
    assert.deepEqual(frame.images[0].rgba, saved, 'output survives destruction');
  } else {
    assert.throws(() => engine.render(0, 960, 540), /without renderer/);
  }
} finally { engine.destroy(); }
assert.throws(() => engine.flush(), /destroyed/);
assert.throws(() => engine.decode(fixture('sample_data_1'), 0), /destroyed/);

const latin = await createCaptionEngine({ ...options, encoding: 3 });
const superimpose = await createCaptionEngine({ ...options, type: 0x81 });
try {
  const result = latin.decode(fixture('sample_data_latin_1'), 0);
  assert.equal(result.status, 2);
  assert.deepEqual(result.caption.regions.map(r => r.y), [411, 437, 463]);
  const result2 = superimpose.decode(statement([0x0c, 0x0e, 0x41], 0x81), 0);
  assert.equal(result2.status, 2);
  assert.equal(result2.caption.type, 0x81);
  if (latin.hasRenderer) { visible(latin.render(0, 960, 540)); visible(superimpose.render(0, 960, 540)); }
} finally { latin.destroy(); superimpose.destroy(); }
await assert.rejects(createCaptionEngine({ ...options, language: 3 }), TypeError);
console.log(`PASS: WASM ${engine.hasRenderer ? 'decoder + FreeType renderer' : 'decoder only'} integration`);
