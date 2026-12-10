import createModule from './aribcaption_wasm.mjs';

export const DecodeStatus = Object.freeze({ error: 0, noCaption: 1, gotCaption: 2 });
export const RenderStatus = Object.freeze({ error: 0, noImage: 1, gotImage: 2, unchanged: 3 });

function timestamp(value) {
  if (!Number.isFinite(value) || Math.abs(value) > Number.MAX_SAFE_INTEGER)
    throw new TypeError('time must be a finite safe number in milliseconds');
}

/** One decoder/renderer, with its own WASM instance and virtual font filesystem. */
export async function createCaptionEngine({
  fonts = [], encoding = 0, type = 0x80, profile = 8, language = 1,
  moduleOptions = {},
} = {}) {
  for (const [value, choices] of [[encoding, [0, 1, 2, 3]], [type, [0x80, 0x81]],
    [profile, [8, 18]], [language, [1, 2]]]) {
    if (!choices.includes(value)) throw new TypeError('invalid decoder configuration');
  }
  if (!Array.isArray(fonts) || fonts.some(f => !(f instanceof Uint8Array) || !f.length))
    throw new TypeError('fonts must be an array of nonempty Uint8Array font files');
  const module = await createModule({ ...moduleOptions });
  if (module.hasRenderer && !fonts.length)
    throw new TypeError('supply at least one TTF/OTF/TTC font in fonts');
  const paths = fonts.map((data, index) => {
    const path = `/font-${index}.bin`;
    module.FS.writeFile(path, data);
    return path;
  });
  const native = new module.CaptionEngine(encoding, type, profile, language);
  let destroyed = false;
  const alive = () => { if (destroyed) throw new Error('caption engine is destroyed'); };
  try {
    if (module.hasRenderer) native.setFonts(paths);
  } catch (error) {
    native.delete();
    throw error;
  }
  return {
    hasRenderer: module.hasRenderer,
    /** PES payload starting at data_identifier (0x80/0x81), without the PES header. */
    decode(payload, ptsMs) {
      alive(); timestamp(ptsMs);
      if (!(payload instanceof Uint8Array) || !payload.length || payload.length > 16 * 1024 * 1024)
        throw new TypeError('payload must be a nonempty Uint8Array, at most 16 MiB');
      return native.decode(payload, ptsMs);
    },
    /** Returns copied, straight-alpha RGBA images positioned in the video frame. */
    render(ptsMs, width, height) {
      alive(); timestamp(ptsMs);
      if (!module.hasRenderer) throw new Error('built without renderer');
      if (!Number.isInteger(width) || !Number.isInteger(height) || width <= 0 || height <= 0 ||
          width > 8192 || height > 8192 || width * height > 16777216)
        throw new RangeError('invalid frame size (maximum 16 megapixels)');
      return native.render(ptsMs, width, height);
    },
    /** Call on seek, channel change or timestamp discontinuity; feed management again. */
    flush() { alive(); native.flush(); },
    destroy() {
      if (destroyed) return;
      native.delete();
      for (const path of paths) module.FS.unlink(path);
      destroyed = true;
    },
  };
}

/** Replace the entire caption overlay, including clearing an expired caption. */
export function paintCaption(context, result) {
  if (result.status === RenderStatus.error) throw new Error('caption rendering failed');
  if (result.status === RenderStatus.unchanged) return;
  context.clearRect(0, 0, context.canvas.width, context.canvas.height);
  // A scratch surface allows source-over compositing of overlapping regions.
  for (const image of result.images) {
    const surface = typeof OffscreenCanvas !== 'undefined'
      ? new OffscreenCanvas(image.width, image.height)
      : Object.assign(document.createElement('canvas'), { width: image.width, height: image.height });
    surface.getContext('2d').putImageData(
      new ImageData(new Uint8ClampedArray(image.rgba), image.width, image.height), 0, 0);
    context.drawImage(surface, image.x, image.y);
  }
}
