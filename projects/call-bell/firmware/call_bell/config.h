// Call Bell settings. Both boards get the same program with the same settings.
#pragma once

// Your own number, 1 to 65535. Both boards must have the same one.
// Pick a number nobody would guess: a board with the same program and number can ring yours.
#define HOUSE_NUMBER 4127

// The buzzer module's signal pin. Keep in step with the wiring in project.json.
#define PIN_BUZZER 26
// Some buzzer modules sound when the pin is LOW. If yours never stops, put LOW here.
#define BUZZER_ON HIGH

// Optional: a real bell push between this pin and GND.
#define PIN_PUSH 25

// The BOOT button on the board is the bell push you start with. It is GPIO 0 on every ESP32 DevKit.
#define BOOT_BUTTON 0

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2

// The radio channel, 1 to 13. Both boards the same. Try 6 or 11 if rings get lost.
#define RADIO_CHANNEL 1
