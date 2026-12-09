/*
 * Copyright (C) 2022 magicxqq <xqq@xqq.im>. All rights reserved.
 *
 * This file is part of libaribcaption.
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

#include <cstdlib>
#include <cstring>
#include <new>
#include "aribcaption/aligned_alloc.hpp"
#include "aribcaption/renderer.h"
#include "aribcaption/renderer.hpp"
#include "base/exception_helper.hpp"
#include "renderer/renderer_impl.hpp"

using namespace aribcaption;
using namespace aribcaption::internal;

static CaptionChar ConstructCaptionCharFromCAPI(const aribcc_caption_char_t& src) {
    CaptionChar dst;
    dst.type = static_cast<CaptionCharType>(src.type);
    dst.codepoint = src.codepoint;
    dst.pua_codepoint = src.pua_codepoint;
    dst.drcs_code = src.drcs_code;
    dst.x = src.x;
    dst.y = src.y;
    dst.char_width = src.char_width;
    dst.char_height = src.char_height;
    dst.char_horizontal_spacing = src.char_horizontal_spacing;
    dst.char_vertical_spacing = src.char_vertical_spacing;
    dst.char_horizontal_scale = src.char_horizontal_scale;
    dst.char_vertical_scale = src.char_vertical_scale;
    dst.text_color = ColorRGBA(
        static_cast<uint8_t>(ARIBCC_COLOR_R(src.text_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_G(src.text_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_B(src.text_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_A(src.text_color))
    );
    dst.back_color = ColorRGBA(
        static_cast<uint8_t>(ARIBCC_COLOR_R(src.back_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_G(src.back_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_B(src.back_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_A(src.back_color))
    );
    dst.stroke_color = ColorRGBA(
        static_cast<uint8_t>(ARIBCC_COLOR_R(src.stroke_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_G(src.stroke_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_B(src.stroke_color)),
        static_cast<uint8_t>(ARIBCC_COLOR_A(src.stroke_color))
    );
    dst.style = static_cast<CharStyle>(src.style);
    dst.enclosure_style = static_cast<EnclosureStyle>(src.enclosure_style);
    memcpy(dst.u8str, src.u8str, sizeof(dst.u8str));
    return dst;
}

static CaptionRegion ConstructCaptionRegionFromCAPI(const aribcc_caption_region_t* src) {
    CaptionRegion region;
    region.x = src->x;
    region.y = src->y;
    region.width = src->width;
    region.height = src->height;
    region.is_ruby = src->is_ruby;

    if (src->chars && src->char_count > 0) {
        region.chars.reserve(src->char_count);
        for (uint32_t i = 0; i < src->char_count; i++) {
            region.chars.emplace_back(ConstructCaptionCharFromCAPI(src->chars[i]));
        }
    }

    return region;
}

static Caption ConstructCaptionFromCAPI(const aribcc_caption_t* src) {
    Caption caption;
    caption.type = static_cast<CaptionType>(src->type);
    caption.flags = static_cast<CaptionFlags>(src->flags);
    caption.iso6392_language_code = src->iso6392_language_code;
    caption.pts = src->pts;
    caption.wait_duration = src->wait_duration;
    caption.plane_width = src->plane_width;
    caption.plane_height = src->plane_height;
    caption.has_builtin_sound = src->has_builtin_sound;
    caption.builtin_sound_id = src->builtin_sound_id;

    if (src->text) {
        caption.text = src->text;
    }

    if (src->regions && src->region_count > 0) {
        caption.regions.reserve(src->region_count);
        for (uint32_t i = 0; i < src->region_count; i++) {
            caption.regions.emplace_back(ConstructCaptionRegionFromCAPI(&src->regions[i]));
        }
    }

    if (src->drcs_map) {
        auto drcs_map = reinterpret_cast<std::unordered_map<uint32_t, DRCS>*>(src->drcs_map);
        caption.drcs_map = *drcs_map;
    }

    return caption;
}

static bool ConvertImageToCAPI(const Image& image, aribcc_image_t* out_image) {
    out_image->width = image.width;
    out_image->height = image.height;
    out_image->stride = image.stride;
    out_image->dst_x = image.dst_x;
    out_image->dst_y = image.dst_y;
    out_image->pixel_format = static_cast<aribcc_pixelformat_t>(image.pixel_format);
    out_image->bitmap = nullptr;
    out_image->bitmap_size = 0;

    if (!image.bitmap.empty()) {
        uint32_t bitmap_size = static_cast<uint32_t>(image.bitmap.size());
        auto* bitmap = reinterpret_cast<uint8_t*>(AlignedAlloc(bitmap_size, Image::kAlignedTo));
        if (!bitmap) {
            return false;
        }
        memcpy(bitmap, image.bitmap.data(), bitmap_size);
        out_image->bitmap = bitmap;
        out_image->bitmap_size = bitmap_size;
    }

    return true;
}

static bool ConvertRenderResultToCAPI(const RenderResult& result, aribcc_render_result_t* out_result) {
    out_result->pts = result.pts;
    out_result->duration = result.duration;

    if (!result.images.empty()) {
        uint32_t image_count = static_cast<uint32_t>(result.images.size());
        auto* images = reinterpret_cast<aribcc_image_t*>(calloc(image_count, sizeof(aribcc_image_t)));
        if (!images) {
            return false;
        }
        out_result->images = images;
        out_result->image_count = image_count;

        for (uint32_t i = 0; i < image_count; i++) {
            if (!ConvertImageToCAPI(result.images[i], &out_result->images[i])) {
                return false;
            }
        }
    }

    return true;
}

extern "C" {

void aribcc_render_result_cleanup(aribcc_render_result_t* render_result) {
    if (!render_result) {
        return;
    }
    if (render_result->images) {
        for (uint32_t i = 0; i < render_result->image_count; i++) {
            aribcc_image_t* image = &render_result->images[i];
            aribcc_image_cleanup(image);
        }
        free(render_result->images);
        render_result->images = nullptr;
        render_result->image_count = 0;
    }
}

aribcc_renderer_t* aribcc_renderer_alloc(aribcc_context_t* context) {
    if (!context) {
        return nullptr;
    }
    ARIBCC_TRY {
        auto ctx = reinterpret_cast<Context*>(context);
        auto impl = new(std::nothrow) RendererImpl(*ctx);
        return reinterpret_cast<aribcc_renderer_t*>(impl);
    } ARIBCC_CATCH_ALL {
        return nullptr;
    }
}

void aribcc_renderer_free(aribcc_renderer_t* renderer) {
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    delete impl;
}

bool aribcc_renderer_initialize(aribcc_renderer_t* renderer,
                                aribcc_captiontype_t caption_type,
                                aribcc_fontprovider_type_t font_provider_type,
                                aribcc_textrenderer_type_t text_renderer_type) {
    if (!renderer) {
        return false;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<RendererImpl*>(renderer);
        return impl->Initialize(static_cast<CaptionType>(caption_type),
                                static_cast<FontProviderType>(font_provider_type),
                                static_cast<TextRendererType>(text_renderer_type));
    } ARIBCC_CATCH_ALL {
        return false;
    }
}

void aribcc_renderer_set_stroke_width(aribcc_renderer_t* renderer, float dots) {
    if (!renderer) {
        return;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    impl->SetStrokeWidth(dots);
}

void aribcc_renderer_set_replace_drcs(aribcc_renderer_t* renderer, bool replace) {
    if (!renderer) {
        return;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    impl->SetReplaceDRCS(replace);
}

void aribcc_renderer_set_force_stroke_text(aribcc_renderer_t* renderer, bool force_stroke) {
    if (!renderer) {
        return;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    impl->SetForceStrokeText(force_stroke);
}

void aribcc_renderer_set_force_no_ruby(aribcc_renderer_t* renderer, bool force_no_ruby) {
    if (!renderer) {
        return;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    impl->SetForceNoRuby(force_no_ruby);
}

void aribcc_renderer_set_force_no_background(aribcc_renderer_t* renderer, bool force_no_background) {
    if (!renderer) {
        return;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    impl->SetForceNoBackground(force_no_background);
}

void aribcc_renderer_set_merge_region_images(aribcc_renderer_t* renderer, bool merge) {
    if (!renderer) {
        return;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    impl->SetMergeRegionImages(merge);
}

bool aribcc_renderer_set_default_font_family(aribcc_renderer_t* renderer,
                                             const char * const * font_family,
                                             size_t family_count,
                                             bool force_default) {
    if (!renderer || (family_count > 0 && !font_family)) {
        return false;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<RendererImpl*>(renderer);
        std::vector<std::string> font_families;
        font_families.reserve(family_count);

        for (size_t i = 0; i < family_count; i++) {
            const char* font = font_family[i];
            if (!font) {
                return false;
            }
            font_families.emplace_back(font);
        }

        return impl->SetDefaultFontFamily(font_families, force_default);
    } ARIBCC_CATCH_ALL {
        return false;
    }
}

bool aribcc_renderer_set_language_specific_font_family(aribcc_renderer_t* renderer,
                                                       uint32_t language_code,
                                                       const char * const * font_family,
                                                       size_t family_count) {
    if (!renderer || (family_count > 0 && !font_family)) {
        return false;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<RendererImpl*>(renderer);
        std::vector<std::string> font_families;
        font_families.reserve(family_count);

        for (size_t i = 0; i < family_count; i++) {
            const char* font = font_family[i];
            if (!font) {
                return false;
            }
            font_families.emplace_back(font);
        }

        return impl->SetLanguageSpecificFontFamily(language_code, font_families);
    } ARIBCC_CATCH_ALL {
        return false;
    }
}

void aribcc_renderer_set_replace_msz_halfwidth_glyph(aribcc_renderer_t* renderer, bool replace) {
    if (!renderer) {
        return;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    impl->SetReplaceMSZHalfWidthGlyph(replace);
}

bool aribcc_renderer_set_frame_size(aribcc_renderer_t* renderer, int frame_width, int frame_height) {
    if (!renderer) {
        return false;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    return impl->SetFrameSize(frame_width, frame_height);
}

bool aribcc_renderer_set_margins(aribcc_renderer_t* renderer, int top, int bottom, int left, int right) {
    if (!renderer) {
        return false;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    return impl->SetMargins(top, bottom, left, right);
}

void aribcc_renderer_set_storage_policy(aribcc_renderer_t* renderer,
                                        aribcc_caption_storage_policy_t storage_policy,
                                        size_t upper_limit) {
    if (!renderer) {
        return;
    }
    auto impl = reinterpret_cast<RendererImpl*>(renderer);
    impl->SetStoragePolicy(static_cast<CaptionStoragePolicy>(storage_policy), upper_limit);
}

bool aribcc_renderer_append_caption(aribcc_renderer_t* renderer, const aribcc_caption_t* caption) {
    if (!renderer || !caption) {
        return false;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<RendererImpl*>(renderer);
        Caption cap = ConstructCaptionFromCAPI(caption);
        return impl->AppendCaption(std::move(cap));
    } ARIBCC_CATCH_ALL {
        return false;
    }
}

aribcc_render_status_t aribcc_renderer_try_render(aribcc_renderer_t* renderer, int64_t pts) {
    if (!renderer) {
        return ARIBCC_RENDER_STATUS_ERROR;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<RendererImpl*>(renderer);
        RenderStatus status = impl->TryRender(pts);
        return static_cast<aribcc_render_status_t>(status);
    } ARIBCC_CATCH_ALL {
        return ARIBCC_RENDER_STATUS_ERROR;
    }
}

aribcc_render_status_t aribcc_renderer_render(aribcc_renderer_t* renderer,
                                              int64_t pts,
                                              aribcc_render_result_t* out_result) {
    if (out_result) {
        memset(out_result, 0, sizeof(*out_result));
    }
    if (!renderer || !out_result) {
        return ARIBCC_RENDER_STATUS_ERROR;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<RendererImpl*>(renderer);

        RenderResult result;
        RenderStatus status = impl->Render(pts, result);

        if (status == RenderStatus::kGotImage || status == RenderStatus::kGotImageUnchanged) {
            if (!ConvertRenderResultToCAPI(result, out_result)) {
                aribcc_render_result_cleanup(out_result);
                memset(out_result, 0, sizeof(*out_result));
                return ARIBCC_RENDER_STATUS_ERROR;
            }
        }

        return static_cast<aribcc_render_status_t>(status);
    } ARIBCC_CATCH_ALL {
        aribcc_render_result_cleanup(out_result);
        memset(out_result, 0, sizeof(*out_result));
        return ARIBCC_RENDER_STATUS_ERROR;
    }
}

void aribcc_renderer_flush(aribcc_renderer_t* renderer) {
    if (!renderer) {
        return;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<RendererImpl*>(renderer);
        impl->Flush();
    } ARIBCC_CATCH_ALL {
    }
}

}  // extern "C"
