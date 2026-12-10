export interface CaptionOptions {
  /** Font bytes, in fallback order. Required by rendering builds. */
  fonts?: Uint8Array[];
  encoding?: 0 | 1 | 2 | 3;
  type?: 0x80 | 0x81;
  profile?: 8 | 18;
  language?: 1 | 2;
  moduleOptions?: { wasmBinary?: Uint8Array | ArrayBuffer; locateFile?: (path: string, prefix: string) => string;
    [key: string]: unknown };
}
export interface CaptionChar {
  text: string; type: number; codepoint: number; puaCodepoint: number; drcsCode: number;
  x: number; y: number; width: number; height: number;
  horizontalSpacing: number; verticalSpacing: number; horizontalScale: number; verticalScale: number;
  textColor: number[]; backgroundColor: number[]; strokeColor: number[];
  style: number; enclosureStyle: number;
}
export interface Caption {
  text: string; pts: number; duration: number | null; flags: number; type: number;
  planeWidth: number; planeHeight: number; builtinSoundId: number | null;
  regions: { x: number; y: number; width: number; height: number; isRuby: boolean; chars: CaptionChar[] }[];
  drcs: { code: number; width: number; height: number; depth: number; depthBits: number;
    pixels: Uint8Array; md5: string; alternativeText: string; alternativeCodepoint: number }[];
}
export interface CaptionImage {
  x: number; y: number; width: number; height: number; rgba: Uint8Array;
}
export interface RenderResult { status: 0 | 1 | 2 | 3; images: CaptionImage[] }
export interface CaptionEngine {
  readonly hasRenderer: boolean;
  decode(payload: Uint8Array, ptsMs: number): { status: 0 | 1 | 2; caption: Caption | null };
  render(ptsMs: number, width: number, height: number): RenderResult;
  flush(): void;
  destroy(): void;
}
export const DecodeStatus: Readonly<{ error: 0; noCaption: 1; gotCaption: 2 }>;
export const RenderStatus: Readonly<{ error: 0; noImage: 1; gotImage: 2; unchanged: 3 }>;
export function createCaptionEngine(options?: CaptionOptions): Promise<CaptionEngine>;
export function paintCaption(context: CanvasRenderingContext2D | OffscreenCanvasRenderingContext2D,
  result: RenderResult): void;
