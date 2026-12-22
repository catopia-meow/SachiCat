#!/usr/bin/env bash
# Affection, achievement and report checks; saves what they drew in the folder given as argument.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CHECK_DIR="$(mktemp -d)"
trap 'rm -rf "$CHECK_DIR"' EXIT
OUTPUT="${1:-$CHECK_DIR}"
mkdir -p "$OUTPUT"
SOURCES=()
for name in KeyMap InputEngine Season IdleMotion Progress CatPhysics Outfits ProgressArt UiTheme CatRenderer DopeyArt CoatPatterns ReportCard ReportWindow; do
    SOURCES+=("$ROOT/Sources/$name.swift")
done
swiftc -swift-version 5 -module-cache-path "$CHECK_DIR/cache" "${SOURCES[@]}" "$ROOT/tests/progress/main.swift" -o "$CHECK_DIR/check" \
    -framework AppKit -framework CoreGraphics -framework QuartzCore -framework IOKit -framework ApplicationServices
cp "$ROOT/Resources/DopeyCat.png" "$CHECK_DIR/DopeyCat.png"
"$CHECK_DIR/check" "$OUTPUT"
