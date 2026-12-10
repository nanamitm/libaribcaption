# Browser / Node.js WebAssembly build

This optional Emscripten target exposes libaribcaption decoding and FreeType
rendering as an ES module. Native builds keep their existing defaults.

## Build

Activate a recent Emscripten SDK and install CMake 3.28+ and Ninja:

```sh
emcmake cmake -S . -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-wasm --target aribcaption_wasm
```

The output directory is `build-wasm/wasm`. Serve it over HTTP (with `.wasm`
served as `application/wasm`), then open `demo.html`. For a local test:

```sh
python -m http.server 8080 --directory build-wasm/wasm
```

No server processing, pthreads, SharedArrayBuffer or cross-origin isolation is
required. FreeType is fetched at the tag pinned in the root CMakeLists.txt.
Fonts are supplied at runtime; no font files are bundled or fetched by the demo.
Use fonts whose redistribution terms fit your application. The current embedded
FreeType configuration accepts TTF/OTF/TTC (face zero); WOFF2 support is disabled.
Browser system fonts and CSS font-family names cannot be used by this backend.

`ARIBCC_BUILD_WASM=OFF` disables the bindings. `ARIBCC_NO_RENDERER=ON` builds a
decoder-only module without FreeType or font files. WASM rendering requires
`ARIBCC_USE_FONT_FILES=ON` and `ARIBCC_USE_FREETYPE=ON` (Emscripten defaults).
The file font provider can also be enabled in native builds; pass font paths to
`SetDefaultFontFamily(paths, true)` and select `FontProviderType::kFontFile` with `TextRendererType::kFreetype`
(and enable `ARIBCC_USE_FREETYPE`).
Other provider defaults remain unchanged.

## API

```js
import { createCaptionEngine, paintCaption } from './aribcaption.mjs';
const fonts = [new Uint8Array(await (await fetch('./caption-font.ttf')).arrayBuffer())];
const engine = await createCaptionEngine({ fonts });
const result = engine.decode(payload, ptsMs);
// Run on your video/audio clock, including intervals with no incoming packets:
paintCaption(canvas.getContext('2d'), engine.render(currentTimeMs, canvas.width, canvas.height));
// Seek / channel change / non-monotonic timestamp: reset and feed management again.
engine.flush();
engine.destroy();
```

Options: `encoding` 0=auto, 1=JIS, 2=UTF-8, 3=Latin; `type` 0x80=caption,
0x81=superimpose; `profile` 8=A, 18=C; `language` 1 or 2. Create separate engines
and overlays for captions and superimpose. `moduleOptions` is passed through to
the Emscripten factory (e.g. `locateFile`, or `wasmBinary` for Node.js).

`decode` takes a nonempty Uint8Array of the **PES payload**, starting at the B24
`data_identifier` byte (0x80/0x81), not TS packets or a complete PES packet. Pass
management and statement packets in transport order, including late packets.
The caller demultiplexes TS/PES, unwraps PTS and converts it to milliseconds on
the same clock used by `render`. Sub-millisecond values are truncated.

Decode status: 0=error, 1=no caption (including management), 2=caption. Caption
metadata includes text, positions, colors, DRCS bitmap data, flags, PTS and
duration (`null` means indefinite). `builtinSoundId` reports PRA; the application
must schedule/play its own sound at the caption PTS. No sound is played here.

Render status: 0=error, 1=no image, 2=new image, 3=unchanged. Images contain x/y,
width/height and tightly packed straight-alpha RGBA Uint8Arrays. Data is copied
out of WASM and remains valid after later calls or destruction. `paintCaption`
composites regions onto a dedicated transparent overlay and clears it when no
caption is present. Do not clear/change that canvas between unchanged results;
a new/replaced canvas needs a fresh engine or a changed frame size.

Rendering is bounded to 16 megapixels (8192 per side) and keeps at most 256
captions; feed incrementally close to the playback clock, not an entire recording
before playback. All returned times use milliseconds. Live discontinuities must
call `flush`; changing language/profile needs a new engine. `destroy` is
idempotent and releases native objects and virtual font files. Other methods
throw after destruction. Decoder-only builds accept `fonts: []`; rendering throws.

## Verification

From the repository root, after building:

```sh
node wasm/test.mjs build-wasm/wasm /path/to/JapaneseFont.ttf
```

This runs the repository caption/DRCS/Latin fixtures through the actual WASM,
checks RGBA output, expiry/clear, resizing, reset, independent engines and copied
buffer ownership. For a decoder-only build omit the font argument.
The demo accepts raw payload files for manual browser checks; it does not demux TS
or provide video playback. This module does not implement TTML (4K/8K subtitles),
an aribb24.js API adapter, or an automatic performance/compatibility guarantee.

Optional browser integration test (Playwright; Chromium or installed Edge on Windows):

```sh
npm install --prefix build-wasm/browser-tools playwright@1.58.2 --no-save --package-lock=false
# Linux/macOS: install Playwright Chromium first
build-wasm/browser-tools/node_modules/.bin/playwright install --with-deps chromium
node wasm/test-browser.mjs build-wasm/wasm /path/to/JapaneseFont.ttf
```

This serves the demo on loopback only, checks Canvas pixels and ES module Worker
rendering, and writes `build-wasm/browser-demo.png`. TypeScript declarations are
included alongside the JavaScript wrapper. The WebAssembly GitHub Actions workflow
runs both module configurations and the browser test; local results do not imply
that the remote workflow has run.

## GitHub Pages

The public demo is hosted at https://nanamitm.github.io/libaribcaption/ .
`.github/workflows/pages.yml` builds and tests the WASM module and publishes only
the static demo, JS/WASM modules and license notices. Pushes to `master` or
`feature/browser-wasm` affecting the demo trigger deployment; manual dispatch is
also available. The repository Pages build source must be set to GitHub Actions.
Font files and user-selected caption data are not included in the published site.

To run the browser integration test against the deployed site instead of localhost:

```sh
ARIBCC_DEMO_URL=https://nanamitm.github.io/libaribcaption/ node wasm/test-browser.mjs build-wasm/wasm /path/to/JapaneseFont.ttf
```
