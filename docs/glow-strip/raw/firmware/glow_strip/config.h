// Glow Strip settings. Change what you need, then put the program on the board again.
#pragma once

// The wire that carries the colours to the strip.
#define PIN_DATA 13

// How many lights the strip has, until you set another number over USB with: lights 60
#define LED_COUNT 30

// The most the strip may take, in milliamperes. The board dims all lights by the same part to stay under it.
// 400 is for a strip that gets its power through the board. Read the guide before you raise it.
#define POWER_LIMIT_MA 400

// Your time zone, in hours east of Greenwich, until a phone tells the board. Bangladesh is 6.
#define ZONE_HOURS "6"

// Where the board asks for the time when it has internet. It works without: then the phone sets the clock.
#define TIME_SERVER_1 "pool.ntp.org"
#define TIME_SERVER_2 "time.google.com"

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
