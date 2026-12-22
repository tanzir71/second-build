// Site Watch settings. Change what you need, then put the program on the board again.
#pragma once

// How often every address is tried, in seconds. An address has to fail twice in a row to count as down.
#define CHECK_EVERY 60

// How long the board waits for an answer, in milliseconds.
#define ANSWER_WITHIN 7000

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
