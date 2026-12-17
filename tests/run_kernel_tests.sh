#!/bin/sh
# Compile and run the host-free Resampler DSP kernel tests.
# Works on Linux (g++) and macOS (clang++). AddressSanitizer checks leaks
# and reads past the end of an input block.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

CXX="${CXX:-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
    CXX=clang++
fi

"$CXX" -std=c++17 -DKERNEL_TEST \
    -fsanitize=address,undefined -fno-omit-frame-pointer -g \
    -I"$ROOT/tests/shim" \
    -I"$ROOT/Resampler/AudioUnit/ResamplerFramework" \
    -x c++ "$ROOT/tests/kernel_block_test.cpp" \
    -x c++ "$ROOT/Resampler/AudioUnit/ResamplerFramework/dsp.cpp" \
    -x c++ "$ROOT/Resampler/AudioUnit/ResamplerFramework/kiss_fft.c" \
    -x c++ "$ROOT/Resampler/AudioUnit/ResamplerFramework/DSPKernel.mm" \
    -lm \
    -o /tmp/resampler_kernel_block_test

/tmp/resampler_kernel_block_test
