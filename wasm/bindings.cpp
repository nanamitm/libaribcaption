// Browser/Node bridge. See ../LICENSE for the project's license.
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <emscripten/bind.h>
#include "aribcaption/aribcaption.hpp"

using namespace aribcaption;
using emscripten::val;

namespace {
// JS numbers are milliseconds, not BigInt/int64 ABI values.
int64_t Timestamp(double value) {
    if (!std::isfinite(value) || std::abs(value) > 9007199254740991.0)
        throw std::invalid_argument("timestamp must be a finite safe number in milliseconds");
    return static_cast<int64_t>(value);
}

val Bytes(const uint8_t* data, size_t size) {
    // Copy before returning; no JS views retain pointers into growable WASM memory.
    return val::global("Uint8Array").new_(val(emscripten::typed_memory_view(size, data)));
}

val Color(ColorRGBA color) {
    val out = val::array();
    out.call<void>("push", color.r, color.g, color.b, color.a);
    return out;
}

val Metadata(const Caption& caption) {
    val out = val::object();
    out.set("text", caption.text);
    out.set("pts", static_cast<double>(caption.pts));
    out.set("duration", caption.wait_duration == DURATION_INDEFINITE ? val::null() : val(static_cast<double>(caption.wait_duration)));
    out.set("flags", static_cast<int>(caption.flags));
    out.set("type", static_cast<int>(caption.type));
    out.set("planeWidth", caption.plane_width);
    out.set("planeHeight", caption.plane_height);
    out.set("builtinSoundId", caption.has_builtin_sound ? val(caption.builtin_sound_id) : val::null());
    val regions = val::array();
    for (const auto& region : caption.regions) {
        val r = val::object();
        r.set("x", region.x); r.set("y", region.y);
        r.set("width", region.width); r.set("height", region.height);
        r.set("isRuby", region.is_ruby);
        val chars = val::array();
        for (const auto& ch : region.chars) {
            val c = val::object();
            c.set("text", std::string(ch.u8str));
            c.set("type", static_cast<int>(ch.type));
            c.set("codepoint", ch.codepoint); c.set("puaCodepoint", ch.pua_codepoint);
            c.set("drcsCode", ch.drcs_code);
            c.set("x", ch.x); c.set("y", ch.y);
            c.set("width", ch.char_width); c.set("height", ch.char_height);
            c.set("horizontalSpacing", ch.char_horizontal_spacing);
            c.set("verticalSpacing", ch.char_vertical_spacing);
            c.set("horizontalScale", ch.char_horizontal_scale);
            c.set("verticalScale", ch.char_vertical_scale);
            c.set("textColor", Color(ch.text_color));
            c.set("backgroundColor", Color(ch.back_color));
            c.set("strokeColor", Color(ch.stroke_color));
            c.set("style", static_cast<int>(ch.style));
            c.set("enclosureStyle", static_cast<int>(ch.enclosure_style));
            chars.call<void>("push", c);
        }
        r.set("chars", chars);
        regions.call<void>("push", r);
    }
    out.set("regions", regions);
    val drcs = val::array();
    for (const auto& entry : caption.drcs_map) {
        const auto& glyph = entry.second;
        val d = val::object();
        d.set("code", entry.first); d.set("width", glyph.width); d.set("height", glyph.height);
        d.set("depth", glyph.depth); d.set("depthBits", glyph.depth_bits);
        d.set("pixels", Bytes(glyph.pixels.data(), glyph.pixels.size()));
        d.set("md5", glyph.md5); d.set("alternativeText", glyph.alternative_text);
        d.set("alternativeCodepoint", glyph.alternative_ucs4);
        drcs.call<void>("push", d);
    }
    out.set("drcs", drcs);
    return out;
}

class BrowserCaption {
public:
    BrowserCaption(int encoding, int type, int profile, int language) : decoder_(context_)
#ifndef ARIBCC_NO_RENDERER
        , renderer_(context_)
#endif
    {
        if (encoding < 0 || encoding > 3 || (type != 0x80 && type != 0x81) ||
            (profile != 8 && profile != 18) || language < 1 || language > 2)
            throw std::invalid_argument("invalid decoder configuration");
        if (!decoder_.Initialize(static_cast<EncodingScheme>(encoding), static_cast<CaptionType>(type),
                                 static_cast<Profile>(profile), static_cast<LanguageId>(language)))
            throw std::runtime_error("decoder initialization failed");
#ifndef ARIBCC_NO_RENDERER
        if (!renderer_.Initialize(static_cast<CaptionType>(type), FontProviderType::kFontFile,
                                  TextRendererType::kFreetype))
            throw std::runtime_error("renderer initialization failed");
        renderer_.SetStoragePolicy(CaptionStoragePolicy::kUpperLimitCount, 256);
#endif
    }

    val Decode(const val& input, double pts) {
        const auto timestamp = Timestamp(pts);
        auto data = emscripten::convertJSArrayToNumberVector<uint8_t>(input);
        DecodeResult decoded;
        auto status = data.empty() ? DecodeStatus::kError :
            decoder_.Decode(data.data(), data.size(), timestamp, decoded);
        val out = val::object();
        out.set("status", static_cast<int>(status));
        out.set("caption", val::null());
        if (status == DecodeStatus::kGotCaption) {
            out.set("caption", Metadata(*decoded.caption));
#ifndef ARIBCC_NO_RENDERER
            if (!renderer_.AppendCaption(std::move(*decoded.caption)))
                throw std::runtime_error("could not queue caption");
#endif
        }
        return out;
    }

    void SetFonts(const val& paths) {
#ifndef ARIBCC_NO_RENDERER
        auto fonts = emscripten::vecFromJSArray<std::string>(paths);
        if (!renderer_.SetDefaultFontFamily(fonts, true))
            throw std::invalid_argument("at least one font file is required");
#else
        throw std::runtime_error("built without renderer");
#endif
    }

    val Render(double pts, int width, int height) {
        const auto timestamp = Timestamp(pts);
        val out = val::object();
        val images = val::array();
#ifndef ARIBCC_NO_RENDERER
        // Bound dimensions before allocating image buffers.
        if (width <= 0 || height <= 0 || width > 8192 || height > 8192 ||
            static_cast<int64_t>(width) * height > 16777216)
            throw std::invalid_argument("invalid frame size (maximum 16 megapixels)");
        if (!renderer_.SetFrameSize(width, height))
            throw std::invalid_argument("invalid frame size");
        RenderResult result;
        auto status = renderer_.Render(timestamp, result);
        out.set("status", static_cast<int>(status));
        for (const auto& image : result.images) {
            val item = val::object();
            item.set("x", image.dst_x); item.set("y", image.dst_y);
            item.set("width", image.width); item.set("height", image.height);
            // Strip aligned row padding for ImageData.
            std::vector<uint8_t> rgba(static_cast<size_t>(image.width) * image.height * 4);
            for (int y = 0; y < image.height; ++y)
                std::copy_n(image.bitmap.data() + static_cast<size_t>(y) * image.stride,
                            image.width * 4, rgba.data() + static_cast<size_t>(y) * image.width * 4);
            item.set("rgba", Bytes(rgba.data(), rgba.size()));
            images.call<void>("push", item);
        }
#else
        throw std::runtime_error("built without renderer");
#endif
        out.set("images", images);
        return out;
    }

    void Flush() {
        decoder_.Flush();
#ifndef ARIBCC_NO_RENDERER
        renderer_.Flush();
#endif
    }

private:
    Context context_;
    Decoder decoder_;
#ifndef ARIBCC_NO_RENDERER
    Renderer renderer_;
#endif
};
}

EMSCRIPTEN_BINDINGS(aribcaption_browser) {
    emscripten::class_<BrowserCaption>("CaptionEngine")
        .constructor<int, int, int, int>()
        .function("decode", &BrowserCaption::Decode)
        .function("setFonts", &BrowserCaption::SetFonts)
        .function("render", &BrowserCaption::Render)
        .function("flush", &BrowserCaption::Flush);
#ifdef ARIBCC_NO_RENDERER
    emscripten::constant("hasRenderer", false);
#else
    emscripten::constant("hasRenderer", true);
#endif
}
