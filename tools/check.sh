#!/usr/bin/env bash
# Compile-check every program in this repository (no board needed).
#
#   tools/check.sh                 # check all programs
#   tools/check.sh path/to/main.c  # check one
#
# Runs `gcc -fsyntax-only -Wall -Wextra` against the KL25Z device headers, so it
# catches typos, undeclared registers, a second main() and similar mistakes. It
# does NOT link, produce firmware or prove the program behaves on hardware.
#
# The programs use both register styles: legacy macros (GPIOB_PDOR) and CMSIS
# structs (GPIOB->PDOR). No single public header has both, so the script
# downloads one of each from pinned commits into .cache/ and joins them with a
# small shim. The headers are not committed: the legacy one is Freescale
# copyright.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CACHE="$ROOT/.cache/kl25z-headers"
CC="${CC:-gcc}"

MBED="https://raw.githubusercontent.com/ARMmbed/mbed-os/d723bf9e55415433e108124ee6d36337feddf1b8"
LEGACY="https://raw.githubusercontent.com/ErichStyger/mcuoneclipse/0e393d4866bcea2982066abbcbd3bd364b42fc6d/Examples/CMSIS/CMSIS_kl25z_app/Project_Headers/MKL25Z4.h"

fetch() { curl -fsSL --retry 3 -o "$2" "$1"; }

if [ ! -f "$CACHE/MKL25Z4.h" ]; then
    echo "Downloading KL25Z headers into $CACHE ..."
    mkdir -p "$CACHE"
    dev="targets/TARGET_Freescale/TARGET_KLXX/TARGET_KL25Z/device"
    core="cmsis/CMSIS_5/CMSIS/TARGET_CORTEX_M/Include"
    fetch "$MBED/$dev/MKL25Z4.h"           "$CACHE/mbed_MKL25Z4.h"
    fetch "$MBED/$dev/system_MKL25Z4.h"    "$CACHE/system_MKL25Z4.h"
    for f in core_cm0plus.h cmsis_version.h cmsis_compiler.h cmsis_gcc.h; do
        fetch "$MBED/$core/$f" "$CACHE/$f"
    done
    fetch "$LEGACY" "$CACHE/legacy_MKL25Z4.h"
    cat > "$CACHE/MKL25Z4.h" <<'EOF'
/* Check-only shim: CMSIS struct-style header + legacy register macros. */
#include "mbed_MKL25Z4.h"
#define GPIOA PTA
#define GPIOB PTB
#define GPIOC PTC
#define GPIOD PTD
#define GPIOE PTE
#include "legacy_MKL25Z4.h"
EOF
fi

if [ $# -gt 0 ]; then
    files=("$@")
else
    mapfile -t files < <(cd "$ROOT" && find examples elevator -name '*.c' | sort)
fi

status=0
for f in "${files[@]}"; do
    path="$f"; [ -f "$path" ] || path="$ROOT/$f"
    # Report only diagnostics from the program itself; joining two vendor
    # headers produces harmless macro-redefinition warnings inside them.
    diags=$("$CC" -fsyntax-only -std=gnu99 -Wall -Wextra -Wno-unused-parameter \
                -I"$CACHE" "$path" 2>&1 | grep -E "^[^:]*$(basename "$path"):[0-9]+:[0-9]+: (error|warning)" || true)
    errors=$(grep -c "error:" <<<"$diags" || true)
    warnings=$(grep -c "warning:" <<<"$diags" || true)
    if [ "$errors" -gt 0 ]; then
        status=1
        printf 'FAIL  %s (%s errors)\n' "$f" "$errors"
    else
        printf 'ok    %s (%s warnings)\n' "$f" "$warnings"
    fi
    [ -n "$diags" ] && sed 's/^/      /' <<<"$diags"
done
exit $status
