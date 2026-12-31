#!/usr/bin/env bash
set -e

ROOT="$(cd "$(dirname "$0")" && pwd)"
SHIM_SRC="$ROOT/src/shim/font_shim.c"
CURL_SRC="$ROOT/src/shim/curl_shim.c"
PLAYER_SRC="$ROOT/src/shim/player_shim.m"
IMAGE_SRC="$ROOT/src/shim/image_shim.m"
SHIM_OBJ="$ROOT/.build/font_shim.o"
CURL_OBJ="$ROOT/.build/curl_shim.o"
PLAYER_OBJ="$ROOT/.build/player_shim.o"
IMAGE_OBJ="$ROOT/.build/image_shim.o"
OUT="${1:-$ROOT/yamufra}"

mkdir -p "$ROOT/.build"

CFLAGS="$(pkg-config --cflags raylib 2>/dev/null || echo '-I/opt/homebrew/include')"

case "$(uname -s)" in
    Darwin) CFLAGS="$CFLAGS -mmacosx-version-min=14.0" ;;
esac

CC="${CC:-clang}"
# shellcheck disable=SC2086
"$CC" -std=c11 -O1 -Wall -Wextra $CFLAGS -c "$SHIM_SRC" -o "$SHIM_OBJ"
# shellcheck disable=SC2086
"$CC" -std=c11 -O1 -Wall -Wextra $CFLAGS -c "$CURL_SRC" -o "$CURL_OBJ"
# shellcheck disable=SC2086
"$CC" -x objective-c -fobjc-arc -O1 -Wall -Wextra $CFLAGS -c "$PLAYER_SRC" -o "$PLAYER_OBJ"
# shellcheck disable=SC2086
"$CC" -x objective-c -fobjc-arc -O1 -Wall -Wextra $CFLAGS -c "$IMAGE_SRC" -o "$IMAGE_OBJ"

if command -v gofra >/dev/null 2>&1; then
    GOFRA=(gofra)
else
    GOFRA=(poetry run gofra)
fi

"${GOFRA[@]}" build "$ROOT/src/main.gof" --cache-dir "$ROOT/.build" -lraylib -lcurl \
    --feature modules \
    --feature string-interpolation \
    --feature struct-methods \
    --feature slices \
    --profile release \
    --no-feature best-fitting-number-inference \
    --linker-arg "$SHIM_OBJ" \
    --linker-arg "$CURL_OBJ" \
    --linker-arg "$PLAYER_OBJ" \
    --linker-arg "$IMAGE_OBJ" \
    --linker-arg=-framework --linker-arg=AVFoundation \
    --linker-arg=-framework --linker-arg=Foundation \
    --linker-arg=-framework --linker-arg=CoreGraphics \
    --linker-arg=-framework --linker-arg=ImageIO \
    -o "$OUT" 
  

echo "built: $OUT"