#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v node >/dev/null; then
    echo "Building TSURU requires Node.js 18 or later" >&2
    exit 1
fi
case "${1:-}" in
    "") target=TSURU.app; check=0 ;;
    check) target=TSURU-check; check=1 ;;
    *) echo "Usage: $0 [check]" >&2; exit 64 ;;
esac
out=build/macos
mkdir -p "$out"
stage=$(mktemp -d "$out/stage.XXXXXX")
cleanup() {
    if [[ -e "$stage/previous" && ! -e "$out/$target" ]]; then
        mv "$stage/previous" "$out/$target" || return 1
    fi
    rm -rf "$stage"
}
trap cleanup EXIT
binary="$stage/$target"
if (( ! check )); then
    contents="$stage/$target/Contents"
    binary="$contents/MacOS/TSURU"
    mkdir -p "$contents/MacOS" "$contents/Resources" "$stage/TSURU.iconset"
    plutil -convert binary1 -o "$contents/Info.plist" macos/Info.plist
    xcrun clang -fobjc-arc -framework AppKit macos/icon.m -o "$stage/icon"
    "$stage/icon" "$stage/TSURU.iconset"
    iconutil -c icns -o "$contents/Resources/TSURU.icns" "$stage/TSURU.iconset"
    if pngcrush=$(xcrun --find pngcrush 2>/dev/null); then
        node macos/compact-icon.mjs "$contents/Resources/TSURU.icns" "$stage" "$pngcrush"
    fi
fi
node macos/metal.mjs "$stage/mac-paper.h" "$stage/lake.metal"
if xcrun metal --version >/dev/null 2>&1; then
    xcrun metal -std=macos-metal2.4 -mmacosx-version-min=12.0 -fsyntax-only "$stage/lake.metal"
fi
xcrun clang -Os -flto -Wl,-dead_strip,-dead_strip_dylibs,-x -I "$stage" -DTSURU_CHECK="$check" \
    -Wall -Wextra -fobjc-arc -mmacosx-version-min=12.0 -arch arm64 \
    -framework AppKit -framework AudioToolbox -framework GameController -framework Metal \
    -framework MetalKit -framework QuartzCore -framework ImageIO -framework CoreGraphics -framework CoreVideo \
    -lz macos/main.m -o "$binary"
xcrun strip -x -S "$binary"
codesign --force --sign - --timestamp=none "$stage/$target"
codesign --verify --strict "$stage/$target"
if [[ -e "$out/$target" ]]; then mv "$out/$target" "$stage/previous"; fi
mv "$stage/$target" "$out/$target"
echo "$out/$target"
