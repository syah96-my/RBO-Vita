#!/bin/sh
# Run from the top of the prepared source tree with a native C compiler.
# Uses only the supplied key file. No writes to the game or its saves.
set -eu
: "${VITASDK:?Set the VitaSDK directory}"
: "${1:?Pass the path of the supplied KeyConfig.v4}"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/masks.h" "$tmp/pad-test" "$tmp/check-pad.c" "$tmp/bar-test" "$tmp/combo-test" "$tmp/stage-test" && rmdir "$tmp"' EXIT
grep -E 'SCE_CTRL_(LTRIGGER|RTRIGGER|UP|DOWN|LEFT|RIGHT|START|SELECT|CROSS|SQUARE|TRIANGLE|CIRCLE) ' "$VITASDK/arm-vita-eabi/include/psp2common/ctrl.h" > "$tmp/masks.h"
cp checks/check-pad.c "$tmp/check-pad.c"
grep '^void dx_set_key(int dik,int down){' core/dx.c >> "$tmp/check-pad.c"
${HOSTCC:-cc} -I. -O2 "$tmp/check-pad.c" -o "$tmp/pad-test"
"$tmp/pad-test" "$1"
${HOSTCC:-cc} -I. -I"$tmp" -O2 checks/check-bar.c -o "$tmp/bar-test"
"$tmp/bar-test"

${HOSTCC:-cc} -I. -I"$tmp" -O2 checks/check-combo.c -o "$tmp/combo-test"
"$tmp/combo-test"
${HOSTCC:-cc} -I. -I"$tmp" -O2 checks/check-stage.c -o "$tmp/stage-test"
"$tmp/stage-test"

