#!/usr/bin/env bash
set -eu
cd -- "$(dirname -- "$0")/source"
if [ -n "${VITASDK:-}" ]; then export PATH="$VITASDK/bin:$PATH"; fi
for tool in make arm-vita-eabi-gcc arm-vita-eabi-size vita-elf-create vita-make-fself vita-mksfoex vita-pack-vpk; do
    command -v "$tool" >/dev/null || { echo "Missing $tool. See README.md." >&2; exit 1; }
done
make -B -j"${JOBS:-4}" RBO-Vita.vpk
