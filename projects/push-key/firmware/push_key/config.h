// Push Key settings. Change what you need, then put the program on the board again.
#pragma once

// How long the board waits for an answer from the other end, in milliseconds.
#define ANSWER_WITHIN 8000

// How long it waits for a second press before it sends, in milliseconds.
#define PRESS_GAP 400

// The BOOT button on the board is the button. It is GPIO 0 on every ESP32 DevKit.
#define BOOT_BUTTON 0

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
