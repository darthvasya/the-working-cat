#!/usr/bin/env bash
# Regenerates the pictures that are made from the core's pixel art:
#   docs/preview.png         previews for the README (pixel and cartoon)
#   assets/AppIcon.icns      macOS app icon
#   windows/res/cat.ico      Windows exe and tray icon
# Needs macOS (Swift + iconutil).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/staging.sh"

swift build -c release --package-path "$SRC" --scratch-path "$SCRATCH" --product CatPreview
BIN="$(swift build -c release --package-path "$SRC" --scratch-path "$SCRATCH" --show-bin-path)/CatPreview"

OUT="$WORK/assets"
rm -rf "$OUT"
"$BIN" frames "$OUT/frames"
"$BIN" icons "$OUT/icons"
iconutil -c icns "$OUT/icons/AppIcon.iconset" -o "$OUT/icons/AppIcon.icns"

mkdir -p "$ROOT/docs" "$ROOT/assets" "$ROOT/windows/res"
cp "$OUT/frames/preview.png" "$ROOT/docs/preview.png"
cp "$OUT/frames/preview-cartoon.png" "$ROOT/docs/preview-cartoon.png"
cp "$OUT/frames/preview-coats.png" "$ROOT/docs/preview-coats.png"
cp "$OUT/frames/preview-styles.png" "$ROOT/docs/preview-styles.png"
cp "$OUT/frames/preview-outlines.png" "$ROOT/docs/preview-outlines.png"
cp "$OUT/frames/preview-figures.png" "$ROOT/docs/preview-figures.png"
cp "$OUT/frames/preview-views.png" "$ROOT/docs/preview-views.png"
cp "$OUT/frames/preview-showcase.png" "$ROOT/docs/preview-showcase.png"
cp "$OUT/icons/AppIcon.icns" "$ROOT/assets/AppIcon.icns"
cp "$OUT/icons/cat.ico" "$ROOT/windows/res/cat.ico"
echo "assets updated"
