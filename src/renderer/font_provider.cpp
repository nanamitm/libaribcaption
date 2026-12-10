/*
 * Copyright (C) 2021 magicxqq <xqq@xqq.im>. All rights reserved.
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

#include <memory>
#include <fstream>
#include "aribcc_config.h"
#include "renderer/font_provider.hpp"

#if defined(ARIBCC_USE_CORETEXT)
    #include "renderer/font_provider_coretext.hpp"
#endif

#if defined(ARIBCC_USE_DIRECTWRITE)
    #include "renderer/font_provider_directwrite.hpp"
#endif

#if defined(ARIBCC_USE_FONTCONFIG)
    #include "renderer/font_provider_fontconfig.hpp"
#endif

#if defined(ARIBCC_IS_ANDROID)
    #include "renderer/font_provider_android.hpp"
#endif

#if defined(ARIBCC_USE_GDI_FONT)
    #include "renderer/font_provider_gdi.hpp"
#endif

#if defined(ARIBCC_USE_FONT_FILES)
// The FreeType renderer opens and validates this file and handles the configured
// fallback list. No host OS font APIs are available in the browser sandbox.
namespace aribcaption {
class FontProviderFiles final : public FontProvider {
public:
    FontProviderType GetType() override { return FontProviderType::kFontFile; }
    bool Initialize() override { return true; }
    void SetLanguage(uint32_t) override {}
    Result<FontfaceInfo, FontProviderError> GetFontFace(const std::string& path) override;
};
}
#endif

namespace aribcaption {

#if defined(ARIBCC_USE_FONT_FILES)
auto FontProviderFiles::GetFontFace(const std::string& path) -> Result<FontfaceInfo, FontProviderError> {
    if (path.empty() || !std::ifstream(path, std::ios::binary).good()) {
        return Err(FontProviderError::kFontNotFound);
    }
    FontfaceInfo face;
    face.family_name = path;
    face.filename = path;
    face.provider_type = FontProviderType::kFontFile;
    return Ok(std::move(face));
}
#endif

std::unique_ptr<FontProvider> FontProvider::Create(FontProviderType type, Context& context) {
    switch (type) {
#if defined(ARIBCC_USE_FONT_FILES)
        case FontProviderType::kFontFile:
            return std::make_unique<FontProviderFiles>();
#endif
#if defined(ARIBCC_USE_CORETEXT)
        case FontProviderType::kCoreText:
            return std::make_unique<FontProviderCoreText>(context);
#endif

#if defined(ARIBCC_USE_DIRECTWRITE)
        case FontProviderType::kDirectWrite:
            return std::make_unique<FontProviderDirectWrite>(context);
#endif

#if defined(ARIBCC_USE_FONTCONFIG)
        case FontProviderType::kFontconfig:
            return std::make_unique<FontProviderFontconfig>(context);
#endif

#if defined(ARIBCC_IS_ANDROID)
        case FontProviderType::kAndroid:
            return std::make_unique<FontProviderAndroid>(context);
#endif

#if defined(ARIBCC_USE_GDI_FONT)
        case FontProviderType::kGDI:
            return std::make_unique<FontProviderGDI>(context);
#endif

        case FontProviderType::kAuto:
        default:
#if defined(_WIN32) && defined(ARIBCC_USE_DIRECTWRITE)
            return std::make_unique<FontProviderDirectWrite>(context);
#elif defined(_WIN32) && defined(ARIBCC_USE_GDI_FONT)
            return std::make_unique<FontProviderGDI>(context);
#elif defined(__APPLE__) && defined(ARIBCC_USE_CORETEXT)
            return std::make_unique<FontProviderCoreText>(context);
#elif defined(ARIBCC_IS_ANDROID)
            return std::make_unique<FontProviderAndroid>(context);
#elif defined(ARIBCC_USE_FONTCONFIG)
            return std::make_unique<FontProviderFontconfig>(context);
#elif defined(ARIBCC_USE_FONT_FILES)
            return std::make_unique<FontProviderFiles>();
#else
            static_assert(false, "No available auto-select FontProvider!");
#endif
    }
}

auto FontProvider::GetFallbackFontFace(uint32_t ucs4,
                                       std::string_view base_family_name) -> Result<FontfaceInfo, FontProviderError> {
    (void)ucs4;
    (void)base_family_name;
    return Err(FontProviderError::kCodePointNotFound);
}

}  // namespace aribcaption
