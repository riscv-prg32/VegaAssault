#!/bin/sh
set -eu
# Resolve the project once; invocation does not depend on the caller's directory.
PROJECT_ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PRG32_ROOT=${PRG32_ROOT:-"$PROJECT_ROOT/../PRG32"}
PRG32_ROOT=$(CDPATH= cd -- "$PRG32_ROOT" && pwd)
ARCHITECTURE=${PRG32_ARCHITECTURE:-esp32c6}
case "$ARCHITECTURE" in
  esp32c6) DEFAULT_OUT=build/grendizer-vega-assault-86.prg32 ;;
  qemu) DEFAULT_OUT=build/grendizer-vega-assault-86-qemu.prg32 ;;
  *) echo 'ERROR: PRG32_ARCHITECTURE must be esp32c6 or qemu' >&2; exit 2 ;;
esac
OUT=${OUT:-$DEFAULT_OUT}
case "$OUT" in /*) ;; *) OUT="$PROJECT_ROOT/$OUT" ;; esac
cd "$PROJECT_ROOT"
# Use the ESP-IDF RISC-V toolchain from ~/.espressif when the caller did not source export.sh.
if ! command -v riscv32-esp-elf-gcc >/dev/null 2>&1; then
  for bin in "$HOME"/.espressif/tools/riscv32-esp-elf/*/riscv32-esp-elf/bin; do
    [ -x "$bin/riscv32-esp-elf-gcc" ] && PATH="$bin:$PATH"
  done
  export PATH
fi
mkdir -p build "$(dirname -- "$OUT")"
# Regenerate every derived asset so the build is reproducible from the generators.
if [ "${SKIP_GENERATE:-0}" != 1 ]; then
  python3 tools/generate_assets.py
  python3 tools/compose_music.py
  python3 tools/generate_sfx.py
fi
python3 tools/check_educational_comments.py
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -ffreestanding -fsyntax-only \
  -I "$PRG32_ROOT/components/prg32/include" \
  -I "$PRG32_ROOT/components/prg32_audio/include" src/game.c
python3 tools/check_relocations.py
python3 tools/pack_audio.py audio/audio.json build/audio.block
cd "$PRG32_ROOT"
python3 -m prg32 cartridge build \
  "$PROJECT_ROOT/src/game.c" \
  --portable \
  --architecture "$ARCHITECTURE" \
  --entry-prefix grendizer_c \
  --name "Vega Assault" \
  --audio-block "$PROJECT_ROOT/build/audio.block" \
  --multiplayer \
  --required-feature audio_mod \
  --required-feature audio_buses \
  --required-feature audio_voices \
  --required-feature saves \
  --out "$OUT"
size=$(wc -c < "$OUT")
limit=131072
printf 'cartridge bytes: %s / %s\n' "$size" "$limit"
[ "$size" -le "$limit" ] || { echo 'ERROR: cartridge exceeds PRG32 128 KiB package limit' >&2; exit 2; }
