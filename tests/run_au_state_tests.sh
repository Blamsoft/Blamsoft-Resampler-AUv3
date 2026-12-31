#!/bin/sh
# Build the macOS framework if needed and run the AU state restore checks.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

FRAMEWORK_DIR="${FRAMEWORK_DIR:-}"
if [ -z "$FRAMEWORK_DIR" ]; then
    DERIVED="$ROOT/build/macos-state-tests"
    xcodebuild \
        -project "$ROOT/Resampler/AudioUnit/Resampler.xcodeproj" \
        -scheme ResamplerMac \
        -configuration Debug \
        -destination "platform=macOS" \
        -derivedDataPath "$DERIVED" \
        build \
        CODE_SIGN_IDENTITY="-" \
        CODE_SIGN_STYLE=Manual \
        ENABLE_HARDENED_RUNTIME=NO >/tmp/resampler_mac_state_build.log
    FRAMEWORK_DIR="$DERIVED/Build/Products/Debug"
    if [ ! -d "$FRAMEWORK_DIR/ResamplerFramework.framework" ]; then
        FRAMEWORK_DIR="$(dirname "$(find "$DERIVED/Build/Products" -type d -name 'ResamplerFramework.framework' | head -n 1)")"
    fi
fi

if [ ! -d "$FRAMEWORK_DIR/ResamplerFramework.framework" ]; then
    echo "ResamplerFramework.framework was not found in $FRAMEWORK_DIR"
    exit 1
fi

clang++ -std=c++17 -fobjc-arc -g \
    -framework Foundation \
    -framework AudioToolbox \
    -framework AVFoundation \
    -framework CoreAudioKit \
    -F "$FRAMEWORK_DIR" \
    -framework ResamplerFramework \
    -I "$ROOT/Resampler/AudioUnit/ResamplerFramework" \
    -Wl,-rpath,"$FRAMEWORK_DIR" \
    "$ROOT/tests/au_state_restore_test.mm" \
    -o /tmp/resampler_au_state_restore_test

/tmp/resampler_au_state_restore_test
