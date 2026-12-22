// Ask Box settings that depend on how you wired it.
// Everything else is set over USB: open the Serial Monitor at 115200 and send "help".
#pragma once

// Pins on an ESP32-S3-DevKitC-1 with 16 MB flash and 8 MB PSRAM (N16R8).
// GPIO 35, 36 and 37 are used by that PSRAM: leave them empty. Keep in step with wiring.json.
#define PIN_MIC_SCK    4
#define PIN_MIC_WS     5
#define PIN_MIC_SD     6
#define PIN_MIC_POWER  7    // reads the microphone's supply. The big button feeds that supply
#define PIN_AMP_BCLK   15
#define PIN_AMP_LRC    16
#define PIN_AMP_DIN    17
#define PIN_AMP_ON     18   // amplifier SD pin: low = silent
#define PIN_RGB        48   // light on the board. 38 on Espressif's version 1.1 board

#define MAX_SECONDS    12   // longest question
#define JAR_MAX        20   // most questions kept for a parent

enum Answer { ANSWERED, NOT_NOW, NO_HELPER };
