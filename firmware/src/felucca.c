/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* LIMINAL basis, built on Felucca (github.com/hugelton/Felucca): one compilation unit (the HAL is header-only).
 * Each file uses what the files above it define, so the order matters. Start reading at main.c (boot, main loop),
 * keys.c (the keyboard, MIDI in), events.c (the shared event layer), synth.c (the sound, on both cores) and ui.c
 * (screen, LEDs, buttons). */

/* ---------------------------------------------------- build options --- */
/* build.py: FELUCCA_<NAME>=0 / 1 in the environment overrides these. Elsewhere: FELUCCA_OTA_RAMONLY (ota.c). */
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1          /* flash driver + storage.c: the settings (ui.c) */
#endif
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1            /* M-UPGRADE update entry (how the installers reach the FM-1); needs FELUCCA_FLASH */
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 0            /* USB CDC-ACM serial port (usb.c); 1 needs a cdc_task of your own in the main loop */
#endif
#ifndef FELUCCA_UAC
#define FELUCCA_UAC 1            /* USB audio input: the master output, 16-bit stereo 44.1 kHz (usb.c) */
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#ifndef FELUCCA_UART
#define FELUCCA_UART 1           /* TRS MIDI IN on UART1 / PH8 */
#endif
#ifndef FELUCCA_BLE_STUB
#define FELUCCA_BLE_STUB 0       /* compile-only BLE stack with a no-radio stub */
#endif
#ifndef FELUCCA_BLE_HW_CHECK
#define FELUCCA_BLE_HW_CHECK 0   /* compile-only WL82 backend check; never starts the radio */
#endif
#ifndef FELUCCA_BLE_RUNTIME
#define FELUCCA_BLE_RUNTIME 0    /* BLE MIDI: Off / Device / Host from the NETWORK view; Off at every boot */
#endif
#if (FELUCCA_BLE_STUB + FELUCCA_BLE_HW_CHECK + FELUCCA_BLE_RUNTIME) > 1
#error "Choose only one BLE build mode"
#endif
#define FELUCCA_BLE (FELUCCA_BLE_STUB || FELUCCA_BLE_HW_CHECK || FELUCCA_BLE_RUNTIME)
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_900"    /* package identity (build.py: the .fwsc marker string) */
#endif
#ifndef FELUCCA_AUDIO_RAM
#define FELUCCA_AUDIO_RAM 0      /* 1 (FELUCCA_AUDIO_RAM=1 build.py; v0.3.5, an experiment for a hardware test): the voices'
                                  * hot functions (voice_render, model_sample, pf_fold, c1_voices; ~20 KB) run from
                                  * internal SRAM, copied with .c1_text at start (tools/build.py's linker script), as M-VAVE's SDK
                                  * does with FM1_AUDIO_CODE: the audio path (~47 KB) is larger than the 32 KB I-cache,
                                  * so every block fetched code again from the SPI flash. Needs FELUCCA_CPU2 (always).
                                  * 0: as before, byte for byte */
#endif
#ifndef FELUCCA_CPU2
#define FELUCCA_CPU2 1           /* 1 (LIMINAL: always): the second core is built in and started at power-on (main.c);
                                  * synth.c renders every other voice on it; a core left running by an earlier firmware
                                  * is held at reset. 0 (FELUCCA_CPU2=0 build.py): none of it */
#endif
#define FM1_CPU1_USED FELUCCA_CPU2   /* hal/fm1_sys.h: the second core is built in; every reset holds it first (its
                                      * waiting loop is in RAM the ROM and the SPL use at boot) */
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v0.1"   /* shown on the screen; build.py --release X.Y */
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif

/* ------------------------------------------------------------- HAL --- */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#if FELUCCA_CPU2
#include "fm1_cpu1.h"
#define C1_ON() fm1_c1_on                    /* synth.c synth_render: a second core is answering */
#define C1_RUN(fn, arg) fm1_cpu1_run(fn, arg)
#define C1_WAIT() fm1_cpu1_wait()
#endif
#define SYNTH_TICKS() fm1_ticks()                /* synth.c: the load balance and the CPU guard's own clock */
#define SYNTH_TICKS_PER_US FM1_TICKS_PER_US
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"

/* ----------------------------------------------------- base, display --- */
#include "libc.c"
#include "lcd.c"
#include "gfx.c"                 /* fonts, palettes, text (build/gen: tools/gen_aa_font.py ...) */

/* --------------------------------------------------------- core, USB --- */
#include "core.h"
#include "usb.c"                 /* USB-MIDI (+ USB audio input), the update SysEx; shared with the loader */
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#if FELUCCA_BLE
#define FELUCCA_BLE_DIAG 0       /* omit diagnostics / console glue */
#include "ble/ble_stack.c"       /* the Optimist stack: the no-radio stub, or the WL82 backend */
#include "ble_app.c"             /* bounded MIDI rings and the Off / Device / Host lifecycle */
#endif
#include "panel.c"

/* ----------------------------------------------------------- sound --- */
#include "c2_audio.c"            /* CODEX 2: the keys, MIDI in, the engine (firmware/codex2) on both cores, the I2S */

/* -------------------------------------------------- storage, update --- */
#include "fm1_flash.h"
#include "storage_hw.c"
#include "storage.c"
#if FELUCCA_OTA
#include "ota.c"
#include "ota_hw.c"
#endif

/* -------------------------------------------------------- UI, main --- */
#include "c2_ui.c"               /* CODEX 2: the screen, LEDs, buttons, settings */
#include "main.c"
