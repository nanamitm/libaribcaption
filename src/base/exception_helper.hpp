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

#ifndef ARIBCAPTION_EXCEPTION_HELPER_HPP
#define ARIBCAPTION_EXCEPTION_HELPER_HPP

// Detect whether C++ exceptions are enabled for the current translation unit.
// GCC/Clang define __cpp_exceptions / __EXCEPTIONS unless -fno-exceptions is given,
// MSVC defines _CPPUNWIND only when /EHsc (or another /EH mode enabling unwinding) is active.
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
    #define ARIBCC_HAS_EXCEPTIONS 1
#else
    #define ARIBCC_HAS_EXCEPTIONS 0
#endif

// ARIBCC_TRY { ... } ARIBCC_CATCH_ALL { ... }
//
// Expands to try / catch (...) when exceptions are enabled. With exceptions disabled
// (ARIBCC_NO_EXCEPTIONS) nothing can throw, so it expands to if (true) / else and the
// catch block becomes dead code, which keeps the C API boundary compiling either way.
#if ARIBCC_HAS_EXCEPTIONS
    #define ARIBCC_TRY try
    #define ARIBCC_CATCH_ALL catch (...)
#else
    #define ARIBCC_TRY if (true)
    #define ARIBCC_CATCH_ALL else
#endif

#endif  // ARIBCAPTION_EXCEPTION_HELPER_HPP
