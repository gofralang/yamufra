#!/usr/bin/env bash
set -e

ROOT="$(cd "$(dirname "$0")" && pwd)"
SHIM_SRC="$ROOT/src/shim/font_shim.c"
API_SRC="$ROOT/src/shim/api_shim.c"
AUDIO_SRC="$ROOT/src/shim/audio_shim.c"
PLAYER_SRC="$ROOT/src/shim/player_shim.m"
SHIM_OBJ="$ROOT/.build/font_shim.o"
API_OBJ="$ROOT/.build/api_shim.o"
AUDIO_OBJ="$ROOT/.build/audio_shim.o"
PLAYER_OBJ="$ROOT/.build/player_shim.o"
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
"$CC" -std=c11 -O1 -Wall -Wextra $CFLAGS -c "$API_SRC" -o "$API_OBJ"
# shellcheck disable=SC2086
"$CC" -std=c11 -O1 -Wall -Wextra $CFLAGS -c "$AUDIO_SRC" -o "$AUDIO_OBJ"
# shellcheck disable=SC2086
"$CC" -x objective-c -fobjc-arc -O1 -Wall -Wextra $CFLAGS -c "$PLAYER_SRC" -o "$PLAYER_OBJ"

if command -v gofra >/dev/null 2>&1; then
    GOFRA=(gofra)
else
    GOFRA=(poetry run gofra)
fi

"${GOFRA[@]}" build "$ROOT/src/main.gof" --cache-dir "$ROOT/.build" -lraylib \
    --linker-arg "$SHIM_OBJ" \
    --linker-arg "$API_OBJ" \
    --linker-arg "$AUDIO_OBJ" \
    --linker-arg "$PLAYER_OBJ" \
    --linker-arg=-framework --linker-arg=AVFoundation \
    --linker-arg=-framework --linker-arg=Foundation \
    --linker-arg=-lcurl \
    -o "$OUT"

echo "built: $OUT"