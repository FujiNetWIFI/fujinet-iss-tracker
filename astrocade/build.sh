#!/usr/bin/env bash
# build.sh -- assemble the Astrocade ISS tracker with zmac.
#
# Usage: ./build.sh            the real client
#        DEMO=1 ./build.sh     canned data, no FujiNet needed (make shot)
#
# Output: build/iss.bin, always exactly 8192 bytes: the assembled code,
# zero-padded, mailbox pages clear, "FUJI" claim signature at 0x1CFC so the
# mailbox stays alive when the image is booted over the network. The layout
# contract is enforced by tools/checkrom.py; tools/checksize.py then prints
# the per-module budget table.
#
# Environment:
#   DEMO=1              build with demo.inc's canned moment
#   ZMAC=path           assembler override
#   FUJI_PICO=path      cartridge bring-up tree, only used as the last place
#                       to look for zmac (default
#                       ~/Workspace/fujinet-firmware/pico/astrocade)
#
# Self-contained, like the other Astrocade FujiNet clients: fujilib.inc,
# HVGLIB.H and the layout checkers are copies kept here.

set -euo pipefail
cd "$(dirname "$0")"

WINDOW=8192
CLAIM_OFF=$((0x1CFC))
ROM_TOP=$((0x1B00))

FUJI_PICO=${FUJI_PICO:-$HOME/Workspace/fujinet-firmware/pico/astrocade}

find_zmac() {
    if [ -n "${ZMAC:-}" ]; then
        echo "$ZMAC"
        return
    fi
    if command -v zmac >/dev/null 2>&1; then
        echo zmac
        return
    fi
    if [ -x "$HOME/Workspace/zmac-1.3/zmac" ]; then
        echo "$HOME/Workspace/zmac-1.3/zmac"
        return
    fi
    local tree="$FUJI_PICO/tools/zmac"
    if [ -d "$tree" ]; then
        if [ ! -x "$tree/zmac" ]; then
            touch "$tree/zmac.c"    # keep it newer than zmac.y: no yacc wanted
            make -C "$tree" zmac >/dev/null
        fi
        echo "$tree/zmac"
        return
    fi
    echo "build.sh: no zmac found; put one on PATH or set ZMAC=" >&2
    exit 1
}

ZMAC=$(find_zmac)
mkdir -p build

DEMO=${DEMO:-0}
echo "DEMO    EQU     $DEMO" > build/flags.inc

# zmac 1.3 resolves INCLUDE against the cwd; assemble from here.
"$ZMAC" -o build/iss.raw -x build/iss.lst iss.asm

size=$(wc -c < build/iss.raw)
if [ "$size" -gt "$ROM_TOP" ]; then
    echo "build.sh: iss is $size bytes, over the $ROM_TOP ROM top" >&2
    exit 1
fi

{
    cat build/iss.raw
    head -c $((WINDOW - size)) /dev/zero
} > build/iss.bin
printf 'FUJI' | dd of=build/iss.bin bs=1 seek=$CLAIM_OFF \
    conv=notrunc status=none
rm -f build/iss.raw

python3 tools/checkrom.py build/iss.bin
python3 tools/checksize.py build/iss.lst
