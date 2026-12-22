#!/usr/bin/env bash
# Focus timer rules and overlay drawing. Never launches the app or changes its settings.
# Pass a directory to keep the rendered pictures.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CHECK_DIR="$(mktemp -d)"
trap 'rm -rf "$CHECK_DIR"' EXIT
swiftc -module-cache-path "$CHECK_DIR/cache" \
 "$ROOT/Sources/KeyMap.swift" "$ROOT/Sources/InputEngine.swift" "$ROOT/Sources/CoatPatterns.swift" "$ROOT/Sources/DopeyArt.swift" \
 "$ROOT/Sources/Season.swift" "$ROOT/Sources/IdleMotion.swift" "$ROOT/Sources/Outfits.swift" "$ROOT/Sources/Progress.swift" "$ROOT/Sources/ProgressArt.swift" "$ROOT/Sources/UiTheme.swift" "$ROOT/Sources/CatMenu.swift" \
 "$ROOT/Sources/CatPhysics.swift" "$ROOT/Sources/CatRenderer.swift" "$ROOT/Sources/FocusTimer.swift" "$ROOT/Sources/Focus.swift" \
 "$ROOT/tests/focus/main.swift" -o "$CHECK_DIR/check" \
 -framework AppKit -framework CoreGraphics -framework QuartzCore -framework IOKit -framework ApplicationServices
cp "$ROOT/Resources/DopeyCat.png" "$CHECK_DIR/DopeyCat.png"
"$CHECK_DIR/check" "${1:-$CHECK_DIR}"
