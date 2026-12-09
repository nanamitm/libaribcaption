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

#ifndef ARIBCAPTION_ALIGNED_ALLOC_HPP
#define ARIBCAPTION_ALIGNED_ALLOC_HPP

#include <cstddef>
#include <cstdlib>
#include <limits>
#include <new>
#include <type_traits>
#include "aribcc_export.h"

namespace aribcaption {

ARIBCC_API void* AlignedAlloc(size_t size, size_t alignment);

ARIBCC_API void AlignedFree(void* ptr);

template <class T, std::size_t N>
class AlignedAllocator {
    static_assert(N >= alignof(void*) && (N & (N - 1)) == 0,
                  "Alignment must be a power of two and at least alignof(void*)");
public:
    using value_type = T;
    using size_type = std::size_t;
    using pointer = std::add_pointer_t<value_type>;
    using const_pointer = std::add_pointer_t<const value_type>;

    template <class U>
    struct rebind {
        using other = AlignedAllocator<U, N>;
    };
public:
    AlignedAllocator() noexcept = default;

    AlignedAllocator(const AlignedAllocator&) noexcept = default;

    template <class U>
    AlignedAllocator(const AlignedAllocator<U, N>&) noexcept {}

    pointer allocate(size_type n, const_pointer hint = nullptr) const {
        (void)hint;
        if (n == 0) {
            return nullptr;
        }
        if (n > (std::numeric_limits<size_type>::max)() / sizeof(T)) {
            OnAllocationFailure();
        }
        size_t size = n * sizeof(T);
        void* ptr = AlignedAlloc(size, N);
        if (!ptr) {
            OnAllocationFailure();
        }
        return reinterpret_cast<pointer>(ptr);
    }

    void deallocate(pointer p, size_type) const noexcept {
        void* ptr = p;
        AlignedFree(ptr);
    }
private:
    // Throws std::bad_alloc when C++ exceptions are available in the including translation unit,
    // otherwise aborts like the standard library does under -fno-exceptions / _HAS_EXCEPTIONS=0.
    [[noreturn]] static void OnAllocationFailure() {
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
        throw std::bad_alloc();
#else
        std::abort();
#endif
    }
};

template <class T, std::size_t M,
          class U, std::size_t N>
static inline bool operator==(const AlignedAllocator<T, M>&,
                              const AlignedAllocator<U, N>&) noexcept {
    return M == N;
}

template <class T, std::size_t M,
          class U, std::size_t N>
static inline bool operator!=(const AlignedAllocator<T, M>& lhs,
                              const AlignedAllocator<U, N>& rhs) noexcept {
    return !(lhs == rhs);
}

}  // namespace aribcaption

#endif  // ARIBCAPTION_ALIGNED_ALLOC_HPP
