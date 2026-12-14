#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Host tests of the sources (no hardware). Run from the repo root:
#   tests/run_tests.sh
# Without build/voynich-codex.fwsc (no ./build.sh yet) the two tests that need the package are skipped.
#   liminal      the keyboard, MIDI in, the event layer and the synth (keys.c, events.c, synth.c), one core and two;
#                also with ASan / UBSan and ThreadSanitizer; writes build/host/liminal.wav
#   storage      the flash store (storage.c): A/B copies, torn writes, bit rot, object map
#   input        the key / button debounce and the encoders of hal/fm1_input.h against the TIMER5 scan
#   MIDI         the TRS MIDI parser and its DMA ring (midi_uart.c); the USB descriptors and USB audio (usb.c)
#   update       the M-UPGRADE entry (ota.c) and the update loader (loader/) against this build's package;
#                the command-line installer (tools/fm1_install.py) against a simulated FM-1
set -e
cd "$(dirname "$0")/.."

run_yale_manifest_tests() {
    echo "== Yale IIIF manifest parser (offline fixtures)"
    python3 tests/yale_manifest_test.py
}
run_yale_manifest_tests
if [ ! -f build/gen/yale_folios.h ]; then      # the f82v scan's header (tools/build.py makes it too)
    python3 tools/gen_yale_folios.py >/dev/null
fi
if [ ! -f build/gen/ui_fonts.h ]; then         # the generated font / palette headers (as ./build.sh makes them)
    mkdir -p build/gen
    python3 tools/gen_aa_font.py build/gen/ui_fonts.h --preset inter-tight >/dev/null
    python3 tools/gen_ui_palettes.py build/gen/ui_palettes.h >/dev/null
fi
OUT=build/host
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
TIMEOUT_CMD=""                              # each test at most 5 minutes (a hang fails it instead of the whole run)
command -v timeout >/dev/null 2>&1 && TIMEOUT_CMD="timeout 300"
run() {                                     # (on GitHub Actions a failure is also an annotation on the run)
    name=$1; shift
    echo "== $name"
    t0=$(date +%s)
    tmo=${TIMEOUT_CMD}
    [ "$1" = san_try ] && tmo=""            # (a shell function: it times its own tries)
    if ! ${tmo} "$@" > "$OUT/last_test.log" 2>&1; then
        cat "$OUT/last_test.log"
        fail=1
        if [ -n "$GITHUB_ACTIONS" ]; then          # the failure and its last lines, readable on the run's page
            tail -n 12 "$OUT/last_test.log" | sed 's/%/%25/g' | awk 'BEGIN{ORS="%0A"} {print}' > "$OUT/last_tail.txt"
            echo "::error title=test failed::$name%0A$(cat "$OUT/last_tail.txt")"
        fi
    else
        cat "$OUT/last_test.log"
    fi
    [ -n "$GITHUB_ACTIONS" ] && echo "::notice title=test time::$name: $(( $(date +%s) - t0 )) s"
    return 0
}

# the sanitizers' memory layout breaks under the high address randomisation of newer kernels (older libasan, as
# Debian 12's: a crash or a hang at random, nothing to do with the code): their tests run without it where we may
NORAND=""
setarch "$(uname -m)" -R true >/dev/null 2>&1 && NORAND="setarch $(uname -m) -R"
if [ -n "$NORAND" ]; then echo "(sanitizers: address randomisation off)"; else echo "(sanitizers: address randomisation on: setarch not allowed here)"; fi
# and where it may not be turned off (a container): a run that dies in the sanitizer's own start-up (DEADLYSIGNAL
# before any test output) is tried again, up to three times; a real failure fails the same way each time
san_try() {
    for t in 1 2 3; do
        if ${TIMEOUT_CMD:+timeout 240} ${NORAND} "$@" > "$OUT/san_try.log" 2>&1; then
            cat "$OUT/san_try.log"
            return 0
        fi
        if ! grep -q "DEADLYSIGNAL\|unexpected memory mapping" "$OUT/san_try.log" || grep -q " ok$\| FAIL$" "$OUT/san_try.log"; then
            cat "$OUT/san_try.log"
            return 1
        fi
        echo "(the sanitizer died at start-up: again, $t of 3)"
    done
    cat "$OUT/san_try.log"
    return 1
}

# CODEX 2 (what the firmware is now): the engine, its rules, and its screen
run "CODEX 2: the engine (models, sum, modulation, players, MIDI) and its rules" sh tests/c2_tests.sh
mkdir -p "$OUT/c2ui"
$CC -Ibuild/gen -o "$OUT/c2_shot" tests/c2_shot.c -lm
run "CODEX 2: the screen, every page drawn, nothing off it, settings round trip (PPMs in $OUT/c2ui)" "$OUT/c2_shot" "$OUT/c2ui"
# CODEX 1 (its files still here, no longer built into the firmware)
$CC -o "$OUT/liminal_test" tests/liminal_test.c -lm -pthread
run "keyboard, MIDI in, events, synth: notes, octave, held notes, voices, pitch, two cores bit for bit" "$OUT/liminal_test" "$OUT/liminal.wav"
${CC%% *} -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
    -o "$OUT/liminal_test_san" tests/liminal_test.c -lm -pthread
run "the same under ASan / UBSan" san_try "$OUT/liminal_test_san"
printf 'int main(void){return 0;}\n' > "$OUT/tsan_probe.c"
if ${CC%% *} -fsanitize=thread -o "$OUT/tsan_probe" "$OUT/tsan_probe.c" 2>/dev/null && ${NORAND} "$OUT/tsan_probe" 2>/dev/null &&
   ${CC%% *} -O1 -g -w -fsanitize=thread -o "$OUT/liminal_test_tsan" tests/liminal_test.c -lm -pthread 2>/dev/null; then
    run "the second core as a real thread, under ThreadSanitizer" san_try "$OUT/liminal_test_tsan"
else
    echo "== skip ThreadSanitizer (not available here)"
fi

rm -rf "$OUT/ui" && mkdir -p "$OUT/ui"
$CC -Ibuild/gen -o "$OUT/ui_shot" tests/ui_shot.c -lm
run "screen: every character drawn, nothing off the screen, settings round trip (PPMs in $OUT/ui)" "$OUT/ui_shot" "$OUT/ui"
mkdir -p "$OUT/ui_ble"
$CC -DSHOT_BLE -Ibuild/gen -o "$OUT/ui_shot_ble" tests/ui_shot.c -lm
run "screen, the BLE build: the NETWORK view (PPMs in $OUT/ui_ble)" "$OUT/ui_shot_ble" "$OUT/ui_ble"


$CC -Ifirmware/src -o "$OUT/ble_midi_test" tests/ble_midi_test.c
run "BLE-MIDI codec: timestamp wrap, running status, realtime, malformed input" "$OUT/ble_midi_test"
$CC -Ifirmware/src -o "$OUT/ble_scan_test" tests/ble_scan_test.c
run "BLE scanner: UUID parsing, scan response, device aging and bounded list" "$OUT/ble_scan_test"

$CC -Ifirmware/src -o "$OUT/ahae_test" tests/ahae_test.c
run "AHAE: fixed-point activity estimator, quality budget and hysteresis" "$OUT/ahae_test"

$CC -Ifirmware/src -o "$OUT/blep_test" tests/blep_test.c
run "BLEP: periodic ramp/pulse edges and one-shot hard-sync residual" "$OUT/blep_test"

$CC -o "$OUT/storage_test" tests/storage_test.c
run "flash storage (A/B, torn writes)" "$OUT/storage_test"

$CC -o "$OUT/input_test" tests/input_test.c
run "keys and buttons: fast press, long release, bouncy contacts (one note each), glitches, encoders" "$OUT/input_test"

$CC -o "$OUT/midi_uart_test" tests/midi_uart_test.c
run "TRS MIDI parser" "$OUT/midi_uart_test"
$CC -Ifirmware/src -o "$OUT/uart_dma_test" tests/uart_dma_test.c -lm
run "TRS UART: pending events, stale counts, exact packets and continuous traffic" "$OUT/uart_dma_test"

HALF=$(sed -n 's/^#define HALF_FRAMES \([0-9]*\).*/\1/p' firmware/src/core.h)
$CC -O2 -DT_CDC=0 -DHALF_FRAMES="$HALF" -o "$OUT/uac_test" tests/uac_test.c -lm
run "USB audio input: descriptors, ring and packets, 44.1 -> 48 kHz resampler" "$OUT/uac_test"
# USB descriptor layouts: CDC UAC LAYOUT CDC-presented 48K (this build: CDC 0, UAC 1, 48K 1)
for v in 0.1.0.1.1 0.1.0.1.0 0.0.0.1.1 1.1.0.1.1 1.1.0.0.1; do
    IFS=. read -r t_cdc t_uac t_lay t_on t_48 <<EOV
$v
EOV
    $CC -DT_CDC="$t_cdc" -DT_UAC="$t_uac" -DT_LAYOUT="$t_lay" -DT_ON="$t_on" -DT_48K="$t_48" -o "$OUT/usb_desc_test" \
        tests/usb_desc_test.c
    run "USB descriptors: CDC $t_cdc (presented $t_on), UAC $t_uac (48 kHz $t_48), layout $t_lay" "$OUT/usb_desc_test"
done

run "installer CLI (fm1_install.py) against a simulated FM-1" python3 tests/install_test.py

if [ -f build/voynich-codex.fwsc ]; then
    $CC -DOWN_PKG=1 -o "$OUT/ota_test" tests/ota_test.c
    run "M-UPGRADE entry (own loader)" "$OUT/ota_test" build/voynich-codex.fwsc
    head -c 200000 build/felucca.bin > "$OUT/old_app.bin"
    python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
    $CC -o "$OUT/ldr_test" tests/ldr_test.c
    run "update loader: other app -> this build" "$OUT/ldr_test" "$OUT/old.fwsc" build/voynich-codex.fwsc
else
    echo "== skip the update entry and loader tests (no build/voynich-codex.fwsc: run ./build.sh first)"
fi

# The FM-1's toolchain has no 64-bit division (__divdi3: the link fails, v0.1.0's first build): none in the firmware
if command -v clang >/dev/null 2>&1 && [ -f build/gen/ui_fonts.h ]; then
    no_div64() {
        clang --target=i386-unknown-none -ffreestanding -O2 -S -emit-llvm -w -Ifirmware/hal -Ifirmware/src -Ibuild/gen \
            firmware/src/felucca.c -o "$OUT/felucca.ll" || return 1
        ! awk '/^define/{fn=$0} /(sdiv|udiv|srem|urem) i64/{print "64-bit division in: " fn; bad=1} END{exit !bad}' "$OUT/felucca.ll"
    }
    echo "== no 64-bit division in the firmware (the FM-1's toolchain has none)"
    no_div64 || { fail=1; [ -n "$GITHUB_ACTIONS" ] && echo "::error title=test failed::64-bit division in the firmware"; }
else
    echo "== skip the 64-bit division check (needs clang and build/gen: tools/gen_aa_font.py, gen_ui_palettes.py)"
fi

[ "$fail" = 0 ] && echo "all tests passed" || { echo "SOME TESTS FAILED"; exit 1; }
