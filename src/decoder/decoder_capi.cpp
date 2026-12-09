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

#include <cstring>
#include <cstdlib>
#include <new>
#include "aribcaption/decoder.h"
#include "aribcaption/decoder.hpp"
#include "base/exception_helper.hpp"
#include "decoder/decoder_impl.hpp"

using namespace aribcaption;
using namespace aribcaption::internal;

static void ConvertCaptionCharToCAPI(const CaptionChar& src, aribcc_caption_char_t* dst) {
    dst->type = static_cast<aribcc_chartype_t>(src.type);
    dst->codepoint = src.codepoint;
    dst->pua_codepoint = src.pua_codepoint;
    dst->drcs_code = src.drcs_code;
    dst->x = src.x;
    dst->y = src.y;
    dst->char_width = src.char_width;
    dst->char_height = src.char_height;
    dst->char_horizontal_spacing = src.char_horizontal_spacing;
    dst->char_vertical_spacing = src.char_vertical_spacing;
    dst->char_horizontal_scale = src.char_horizontal_scale;
    dst->char_vertical_scale = src.char_vertical_scale;
    dst->text_color = ARIBCC_MAKE_RGBA(src.text_color.r, src.text_color.g, src.text_color.b, src.text_color.a);
    dst->back_color = ARIBCC_MAKE_RGBA(src.back_color.r, src.back_color.g, src.back_color.b, src.back_color.a);
    dst->stroke_color = ARIBCC_MAKE_RGBA(src.stroke_color.r, src.stroke_color.g, src.stroke_color.b, src.stroke_color.a);
    dst->style = static_cast<aribcc_charstyle_t>(src.style);
    dst->enclosure_style = static_cast<aribcc_enclosurestyle_t>(src.enclosure_style);
    memcpy(dst->u8str, src.u8str, sizeof(dst->u8str));
}

static bool ConvertCaptionRegionToCAPI(const CaptionRegion& region, aribcc_caption_region_t* out_region) {
    out_region->x = region.x;
    out_region->y = region.y;
    out_region->width = region.width;
    out_region->height = region.height;
    out_region->is_ruby = region.is_ruby;
    out_region->chars = nullptr;
    out_region->char_count = 0;

    if (!region.chars.empty()) {
        uint32_t count = static_cast<uint32_t>(region.chars.size());
        auto* chars = reinterpret_cast<aribcc_caption_char_t*>(
            calloc(count, sizeof(aribcc_caption_char_t))
        );
        if (!chars) {
            return false;
        }
        out_region->chars = chars;
        out_region->char_count = count;

        for (uint32_t i = 0; i < count; i++) {
            ConvertCaptionCharToCAPI(region.chars[i], &out_region->chars[i]);
        }
    }

    return true;
}

static bool ConvertCaptionToCAPI(Caption&& caption, aribcc_caption_t* out_caption) {
    out_caption->type = static_cast<aribcc_captiontype_t>(caption.type);
    out_caption->flags = static_cast<aribcc_captionflags_t>(caption.flags);
    out_caption->iso6392_language_code = caption.iso6392_language_code;
    out_caption->pts = caption.pts;
    out_caption->wait_duration = caption.wait_duration;
    out_caption->plane_width = caption.plane_width;
    out_caption->plane_height = caption.plane_height;
    out_caption->has_builtin_sound = caption.has_builtin_sound;
    out_caption->builtin_sound_id = caption.builtin_sound_id;

    if (!caption.text.empty()) {
        char* text = reinterpret_cast<char*>(malloc(caption.text.length() + 1));
        if (!text) {
            return false;
        }
        memcpy(text, caption.text.c_str(), caption.text.length() + 1);
        out_caption->text = text;
    }

    if (!caption.regions.empty()) {
        uint32_t region_count = static_cast<uint32_t>(caption.regions.size());
        auto* regions = reinterpret_cast<aribcc_caption_region_t*>(
            calloc(region_count, sizeof(aribcc_caption_region_t))
        );
        if (!regions) {
            return false;
        }
        out_caption->regions = regions;
        out_caption->region_count = region_count;

        for (uint32_t i = 0; i < region_count; i++) {
            if (!ConvertCaptionRegionToCAPI(caption.regions[i], &out_caption->regions[i])) {
                return false;
            }
        }
    }

    if (!caption.drcs_map.empty()) {
        auto drcs_map = new(std::nothrow) std::unordered_map<uint32_t, DRCS>(std::move(caption.drcs_map));
        if (!drcs_map) {
            return false;
        }
        out_caption->drcs_map = reinterpret_cast<aribcc_drcsmap_t*>(drcs_map);
    }

    return true;
}

extern "C" {

aribcc_decoder_t* aribcc_decoder_alloc(aribcc_context_t* context) {
    if (!context) {
        return nullptr;
    }
    ARIBCC_TRY {
        auto ctx = reinterpret_cast<Context*>(context);
        auto impl = new(std::nothrow) DecoderImpl(*ctx);
        return reinterpret_cast<aribcc_decoder_t*>(impl);
    } ARIBCC_CATCH_ALL {
        return nullptr;
    }
}

void aribcc_decoder_free(aribcc_decoder_t* decoder) {
    auto impl = reinterpret_cast<DecoderImpl*>(decoder);
    delete impl;
}

bool aribcc_decoder_initialize(aribcc_decoder_t* decoder,
                               aribcc_encoding_scheme_t encoding_scheme,
                               aribcc_captiontype_t caption_type,
                               aribcc_profile_t profile,
                               aribcc_languageid_t language_id) {
    if (!decoder) {
        return false;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<DecoderImpl*>(decoder);
        return impl->Initialize(static_cast<EncodingScheme>(encoding_scheme),
                                static_cast<CaptionType>(caption_type),
                                static_cast<Profile>(profile),
                                static_cast<LanguageId>(language_id));
    } ARIBCC_CATCH_ALL {
        return false;
    }
}

void aribcc_decoder_set_encoding_scheme(aribcc_decoder_t* decoder, aribcc_encoding_scheme_t encoding_scheme) {
    if (!decoder) {
        return;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<DecoderImpl*>(decoder);
        impl->SetEncodingScheme(static_cast<EncodingScheme>(encoding_scheme));
    } ARIBCC_CATCH_ALL {
    }
}

void aribcc_decoder_set_caption_type(aribcc_decoder_t* decoder, aribcc_captiontype_t type) {
    if (!decoder) {
        return;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<DecoderImpl*>(decoder);
        impl->SetCaptionType(static_cast<CaptionType>(type));
    } ARIBCC_CATCH_ALL {
    }
}

void aribcc_decoder_set_profile(aribcc_decoder_t* decoder, aribcc_profile_t profile) {
    if (!decoder) {
        return;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<DecoderImpl*>(decoder);
        impl->SetProfile(static_cast<Profile>(profile));
    } ARIBCC_CATCH_ALL {
    }
}

void aribcc_decoder_switch_language(aribcc_decoder_t* decoder, aribcc_languageid_t language_id) {
    if (!decoder) {
        return;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<DecoderImpl*>(decoder);
        impl->SwitchLanguage(static_cast<LanguageId>(language_id));
    } ARIBCC_CATCH_ALL {
    }
}

void aribcc_decoder_set_replace_msz_fullwidth_ascii(aribcc_decoder_t* decoder, bool replace) {
    if (!decoder) {
        return;
    }
    auto impl = reinterpret_cast<DecoderImpl*>(decoder);
    impl->SetReplaceMSZFullWidthAlphanumeric(replace);
}

void aribcc_decoder_set_replace_msz_fullwidth_japanese(aribcc_decoder_t* decoder, bool replace) {
    if (!decoder) {
        return;
    }
    auto impl = reinterpret_cast<DecoderImpl*>(decoder);
    impl->SetReplaceMSZFullWidthJapanese(replace);
}

uint32_t aribcc_decoder_query_iso6392_language_code(aribcc_decoder_t* decoder, aribcc_languageid_t language_id) {
    if (!decoder) {
        return 0;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<DecoderImpl*>(decoder);
        return impl->QueryISO6392LanguageCode(static_cast<LanguageId>(language_id));
    } ARIBCC_CATCH_ALL {
        return 0;
    }
}

aribcc_decode_status_t aribcc_decoder_decode(aribcc_decoder_t* decoder,
                                             const uint8_t* pes_data,
                                             size_t length,
                                             int64_t pts,
                                             aribcc_caption_t* out_caption) {
    if (out_caption) {
        memset(out_caption, 0, sizeof(*out_caption));
    }
    if (!decoder || !out_caption) {
        return ARIBCC_DECODE_STATUS_ERROR;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<DecoderImpl*>(decoder);

        DecodeResult result;
        auto status = impl->Decode(pes_data, length, pts, result);

        if (status == DecodeStatus::kGotCaption) {
            Caption* caption = result.caption.get();
            if (!caption || !ConvertCaptionToCAPI(std::move(*caption), out_caption)) {
                aribcc_caption_cleanup(out_caption);
                memset(out_caption, 0, sizeof(*out_caption));
                return ARIBCC_DECODE_STATUS_ERROR;
            }
        }

        return static_cast<aribcc_decode_status_t>(status);
    } ARIBCC_CATCH_ALL {
        aribcc_caption_cleanup(out_caption);
        memset(out_caption, 0, sizeof(*out_caption));
        return ARIBCC_DECODE_STATUS_ERROR;
    }
}

void aribcc_decoder_flush(aribcc_decoder_t* decoder) {
    if (!decoder) {
        return;
    }
    ARIBCC_TRY {
        auto impl = reinterpret_cast<DecoderImpl*>(decoder);
        impl->Flush();
    } ARIBCC_CATCH_ALL {
    }
}

}  // extern "C"
