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

#include <cassert>
#include <cstdint>
#include <limits>
#include "renderer/bitmap.hpp"

namespace aribcaption {

Image Bitmap::ToImage(Bitmap&& bmp) {
    Image image;

    image.width = bmp.width();
    image.height = bmp.height();
    image.stride = bmp.stride();
    image.pixel_format = bmp.pixel_format();
    image.bitmap = std::move(bmp.pixels);

    bmp.width_ = 0;
    bmp.height_ = 0;
    bmp.stride_ = 0;

    return image;
}

Bitmap Bitmap::FromImage(Image&& image) {
    Bitmap bitmap;

    bitmap.width_ = image.width;
    bitmap.height_ = image.height;
    bitmap.stride_ = image.stride;
    bitmap.pixel_format_ = image.pixel_format;

    bitmap.pixels = std::move(image.bitmap);

    return bitmap;
}

Bitmap::Bitmap(int width, int height, PixelFormat pixel_format) :
      width_(0), height_(0), stride_(0), pixel_format_(pixel_format) {
    if (width <= 0 || height <= 0 || pixel_format != PixelFormat::kRGBA8888) {
        return;
    }

    size_t row_bytes = static_cast<size_t>(width) * 4;
    size_t remainder = row_bytes % kAlignedTo;
    if (remainder) {
        size_t padding = kAlignedTo - remainder;
        if (row_bytes > std::numeric_limits<size_t>::max() - padding) {
            return;
        }
        row_bytes += padding;
    }

    if (row_bytes > static_cast<size_t>(std::numeric_limits<int>::max())) {
        return;
    }

    size_t height_sz = static_cast<size_t>(height);
    if (row_bytes > static_cast<size_t>(std::numeric_limits<int>::max()) / height_sz) {
        return;
    }

    size_t total_bytes = row_bytes * height_sz;
    pixels.resize(total_bytes);
    width_ = width;
    height_ = height;
    stride_ = static_cast<int>(row_bytes);
}

}  // namespace aribcaption
