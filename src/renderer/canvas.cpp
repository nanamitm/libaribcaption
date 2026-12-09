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

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include "base/always_inline.hpp"
#include "renderer/alphablend.hpp"
#include "renderer/bitmap.hpp"
#include "renderer/canvas.hpp"

namespace aribcaption {

Canvas::Canvas(Bitmap& target_bitmap) : bitmap_(target_bitmap) {}

Canvas::~Canvas() = default;

void Canvas::ClearColor(ColorRGBA color) {
    if (bitmap_.width() <= 0 || bitmap_.height() <= 0) {
        return;
    }
    auto line_width = static_cast<size_t>(bitmap_.width());
    for (int y = 0; y < bitmap_.height(); y++) {
        ColorRGBA* line_begin = bitmap_.GetPixelAt(0, y);
        alphablend::FillLine(line_begin, color, line_width);
    }
}

void Canvas::ClearRect(ColorRGBA color, const Rect& rect) {
    Rect clipped = Rect::ClipRect(bitmap_.GetRect(), rect);

    if (clipped.width() <= 0 || clipped.height() <= 0) {
        return;
    }

    auto line_width = static_cast<size_t>(clipped.width());

    for (int y = clipped.top; y < clipped.bottom; y++) {
        ColorRGBA* line_begin = bitmap_.GetPixelAt(clipped.left, y);
        alphablend::FillLine(line_begin, color, line_width);
    }
}

void Canvas::DrawRect(ColorRGBA fg_color, const Rect& rect) {
    Rect clipped = Rect::ClipRect(bitmap_.GetRect(), rect);

    if (clipped.width() <= 0 || clipped.height() <= 0) {
        return;
    }

    auto line_width = static_cast<size_t>(clipped.width());

    for (int y = clipped.top; y < clipped.bottom; y++) {
        ColorRGBA* line_begin = bitmap_.GetPixelAt(clipped.left, y);
        alphablend::BlendColorToLine(line_begin, fg_color, line_width);
    }
}

using BlendLineFunc = void (*)(ColorRGBA* __restrict dest, const ColorRGBA* __restrict src, size_t width);

template <BlendLineFunc kBlendLine>
static ALWAYS_INLINE void BlendBitmap(Bitmap& target, const Bitmap& bmp, const Rect& rect) {
    if (target.width() <= 0 || target.height() <= 0 || bmp.width() <= 0 || bmp.height() <= 0) {
        return;
    }
    if (bmp.width() != rect.width() || bmp.height() != rect.height()) {
        assert(bmp.width() == rect.width() && bmp.height() == rect.height());
        return;
    }

    Rect clipped = Rect::ClipRect(target.GetRect(), rect);

    if (clipped.width() <= 0 || clipped.height() <= 0) {
        return;
    }

    int clip_x_offset = clipped.left - rect.left;
    int clip_y_offset = clipped.top - rect.top;
    auto line_width = static_cast<size_t>(clipped.width());

    for (int y = clipped.top; y < clipped.bottom; y++) {
        ColorRGBA* dest_begin = target.GetPixelAt(clipped.left, y);
        const ColorRGBA* src_begin = bmp.GetPixelAt(clip_x_offset, clip_y_offset + y - clipped.top);
        kBlendLine(dest_begin, src_begin, line_width);
    }
}

void Canvas::DrawBitmap(const Bitmap& bmp, const Rect& rect) {
    BlendBitmap<alphablend::BlendLine>(bitmap_, bmp, rect);
}

template <BlendLineFunc kBlendLine>
static ALWAYS_INLINE void BlendBitmapAt(Bitmap& target, const Bitmap& bmp, int target_x, int target_y) {
    if (target.width() <= 0 || target.height() <= 0 || bmp.width() <= 0 || bmp.height() <= 0) {
        return;
    }
    int64_t x0 = target_x;
    int64_t y0 = target_y;
    int64_t x1 = x0 + static_cast<int64_t>(bmp.width());
    int64_t y1 = y0 + static_cast<int64_t>(bmp.height());

    int64_t clip_left = std::max<int64_t>(0, x0);
    int64_t clip_top = std::max<int64_t>(0, y0);
    int64_t clip_right = std::min<int64_t>(target.width(), x1);
    int64_t clip_bottom = std::min<int64_t>(target.height(), y1);

    if (clip_right <= clip_left || clip_bottom <= clip_top) {
        return;
    }

    int clip_x_offset = static_cast<int>(clip_left - x0);
    int clip_y_offset = static_cast<int>(clip_top - y0);
    auto line_width = static_cast<size_t>(clip_right - clip_left);

    for (int y = static_cast<int>(clip_top); y < static_cast<int>(clip_bottom); y++) {
        ColorRGBA* dest_begin = target.GetPixelAt(static_cast<int>(clip_left), y);
        const ColorRGBA* src_begin = bmp.GetPixelAt(clip_x_offset, clip_y_offset + y - static_cast<int>(clip_top));
        kBlendLine(dest_begin, src_begin, line_width);
    }
}

void Canvas::DrawBitmap(const Bitmap& bmp, int target_x, int target_y) {
    BlendBitmapAt<alphablend::BlendLine>(bitmap_, bmp, target_x, target_y);
}

void Canvas::DrawPremultipliedBitmap(const Bitmap& bmp, const Rect& rect) {
    BlendBitmap<alphablend::BlendLine_PremultipliedSrc>(bitmap_, bmp, rect);
}

void Canvas::DrawPremultipliedBitmap(const Bitmap& bmp, int target_x, int target_y) {
    BlendBitmapAt<alphablend::BlendLine_PremultipliedSrc>(bitmap_, bmp, target_x, target_y);
}

}  // namespace aribcaption
