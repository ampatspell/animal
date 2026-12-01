#!/bin/sh

# Formats every C/C++ source under src/ (cat_frames.{h,cpp} keep their layout: they start with "clang-format off").
cd "$(dirname "$0")/.." || exit 1
find src \( -name '*.cpp' -o -name '*.h' \) ! -name build_time.h -print0 | xargs -0 clang-format --verbose -i
