/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Basis core: the sizes and the few shared values every other file uses.
 * Everything here is deliberately small; grow it as your firmware grows. */
#include <stdint.h>

/* ------------------------------------------------------------ audio --- */
#define FS 44100                 /* nominal sample rate (the I2S clock runs at ~44,117.6 Hz) */
#define HALF_FRAMES 128          /* I2S half buffer: 2.9 ms; one audio interrupt renders one half */
/* BLE MIDI (ble_app.c; without it main.c's stubs): its lifecycle for the NETWORK view. Never persisted: every boot
 * starts Off until the player turns the radio on */
enum { BLE_APP_OFF = 0, BLE_APP_DEVICE = 1, BLE_APP_HOST = 2 };
enum { BLE_APP_ST_OFF = 0, BLE_APP_ST_ADVERTISING, BLE_APP_ST_SCANNING,
       BLE_APP_ST_CONNECTING, BLE_APP_ST_CONNECTED, BLE_APP_ST_READY, BLE_APP_ST_ERROR };
void ble_app_init(void);
int ble_app_set_mode(uint8_t mode);
uint8_t ble_app_mode(void);
uint8_t ble_app_status(void);
int ble_app_scan_start(void);
uint8_t ble_app_scan_count(void);
int ble_app_scan_device(uint8_t index, char name[24], int *rssi);
int ble_app_connect(uint8_t index);
int ble_app_meter_select(uint8_t index);   /* the HAND meter (v0.3.2): a scanned device's RSSI words */
uint32_t ble_app_meter(uint16_t *w, uint32_t max, uint32_t *age_ms);
int32_t ble_app_air(uint32_t *age_ms, uint32_t *reports);   /* the AIR (v0.3.8): every device around, Q8 */
void ble_app_hand(int on);
uint32_t ble_app_last_hang(uint32_t *ms, uint32_t *mode, uint32_t *stop);   /* (v0.3.8) where the last run stopped */
void ble_app_disconnect(void);
void ble_app_task(void);
int ble_app_sysex_send(const uint8_t *b, uint32_t n);   /* SYNAPTIC frames (synnet.c) */
int ble_app_sysex_take(uint8_t *b, uint32_t max);

#define CTL 32                   /* frames per block: keys and MIDI are handled once a block (~0.7 ms) */
#define NVOICE 8                 /* synth voices (synth.c); every other sounding voice renders on the second core */

/* --------------------------------------------------------- keyboard --- */
#define NKEYS 27u                /* the note keys: bit n of fm1_in.notes, 0 = F3 .. 26 = G5 */
#define KEY_BASE_NOTE 53         /* key 0 at octave 0: F3 = MIDI note 53 */
#define OCT_MIN (-3)
#define OCT_MAX 3

/* ----------------------------------------------------------- system --- */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")   /* slot store before the index update */
static volatile uint32_t fm1_ms;  /* milliseconds since boot (TIMER4-based, TIMER5 ISR in main.c) */

/* boot-loop guard (main.c): two boots in a row that die in the first 30 s -> UBOOT */
#define BOOTGUARD_MAGIC 0x42475244u
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));

static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }


#include "sys.h"                 /* the shared state (LIMINAL) */
