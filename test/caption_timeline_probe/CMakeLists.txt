#
# Copyright (C) 2021 magicxqq <xqq@xqq.im>. All rights reserved.
#
# This file is part of libaribcaption.
#
# Permission to use, copy, modify, and distribute this software for any
# purpose with or without fee is hereby granted, provided that the above
# copyright notice and this permission notice appear in all copies.
#
# THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
# WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
# MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
# ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
# WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
# ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
# OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
#
# caption_timeline_probe: variant of caption2srt that dumps a CSV timeline
# (index,startMs,durationMs,text) instead of an SRT file, for comparison
# against mmts-dsfilter's own subtitle schedule dump ("Tool A" / "Tool B"
# subtitle timing verification).

cmake_minimum_required(VERSION 3.28)

find_path(AVCODEC_INCLUDE_DIR libavcodec/avcodec.h)
find_library(AVCODEC_LIBRARY avcodec)

find_path(AVFORMAT_INCLUDE_DIR libavformat/avformat.h)
find_library(AVFORMAT_LIBRARY avformat)

find_path(AVUTIL_INCLUDE_DIR libavutil/avutil.h)
find_library(AVUTIL_LIBRARY avutil)

if(NOT (AVCODEC_INCLUDE_DIR AND AVCODEC_LIBRARY AND AVFORMAT_INCLUDE_DIR AND AVFORMAT_LIBRARY AND
        AVUTIL_INCLUDE_DIR AND AVUTIL_LIBRARY))
    message(STATUS "FFmpeg libraries not found, skipping test_caption_timeline_probe")
    return()
endif()

# Directory holding the avcodec/avformat/avutil runtime DLLs matching
# AVCODEC_LIBRARY/AVFORMAT_LIBRARY above (defaults to the vcpkg layout also
# used by mmts-dsfilter.vcxproj's post-build step).
set(FFMPEG_BIN_DIR "C:/vcpkg/packages/ffmpeg_x64-windows/bin" CACHE PATH
    "Directory containing avcodec-*.dll/avformat-*.dll/avutil-*.dll")

add_executable(test_caption_timeline_probe
    EXCLUDE_FROM_ALL
        main.cpp
)

target_compile_features(test_caption_timeline_probe
    PRIVATE
        cxx_std_17
)

target_include_directories(test_caption_timeline_probe
    PRIVATE
        ${AVCODEC_INCLUDE_DIR}
        ${AVFORMAT_INCLUDE_DIR}
        ${AVUTIL_INCLUDE_DIR}
)

target_link_libraries(test_caption_timeline_probe
    PRIVATE
        aribcaption
        ${AVCODEC_LIBRARY}
        ${AVFORMAT_LIBRARY}
        ${AVUTIL_LIBRARY}
)

set_target_properties(test_caption_timeline_probe
    PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)

if(WIN32 AND EXISTS "${FFMPEG_BIN_DIR}")
    # avformat/avcodec pull in the other ffmpeg DLLs at load time even though
    # this tool only calls into avformat/avcodec/avutil directly, so copy the
    # whole set rather than guessing which ones are actually needed.
    file(GLOB _ffmpeg_runtime_dlls "${FFMPEG_BIN_DIR}/*.dll")
    foreach(_dll ${_ffmpeg_runtime_dlls})
        add_custom_command(TARGET test_caption_timeline_probe POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${_dll}" "$<TARGET_FILE_DIR:test_caption_timeline_probe>"
        )
    endforeach()
endif()
