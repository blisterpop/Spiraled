/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (MONSUN) */
/* SPIRALED by blisterpop, after MONSUN by swtdr34mz: ein monophoner Synth für das M-VAVE FM-1 (auf fm1-base) nach dem Konzept des Dreadbox Typhon.
 * Dieser Header ist die App-Hälfte des Vertrags mit der Plattform (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "SPIRALED"
#ifndef APP_VERSION
#define APP_VERSION "1.0.3"          /* keep in step with VERSION (a release build passes its own) */
#endif
#define APP_SPLASH_RGB RGB(250, 212, 30)
#define APP_SPLASH                       /* app_splash: der eigene Startbildschirm (still MONSUN's rain and swirl) */
#define APP_BLOCK 128u                   /* Frames pro Audioblock: 2.9 ms bei 44.1 kHz (eine Tastatur: wenig Latenz) */
#define APP_TOUCH                        /* Anschlagdynamik von den Tasten (lib/touch.h) */
#define APP_CANVAS_PX (240u * 110u)      /* der Bildschirm in Streifen bis 110 Zeilen (das Delay braucht den Pool) */

/* der Speicher: die Einstellungen (mit dem Klang in Arbeit), die Panel-Kalibrierung (die der Plattform), und die
 * 16 Preset-Plätze in zwei Bänken zu je 8 */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BANK_A, OBJ_BANK_B, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xDA000u}
/* SPIRALED: backup and restore of the sounds and settings (fm1.toml backup = true; the browser player's Save backup /
 * Load backup, fm1-base tools/fm1_backup.py). Never the panel's calibration. */
#define APP_BACKUP_OBJS {OBJ_SETTINGS, OBJ_BANK_A, OBJ_BANK_B}
#define APP_BACKUP_MAGIC 0x4B425053u            /* "SPBK" */
#define APP_BACKUP_VERSION 2u               /* 2: the DEST work (30 destinations); 1: 21 */
#define APP_BACKUP_WHAT "replaces all 16 sounds and the settings"
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_splash(void);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
