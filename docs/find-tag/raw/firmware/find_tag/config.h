// Find Tag settings. Change what you need, then put the program on the board again.
#pragma once

// How often the tag sends its message, in milliseconds. 2000 is what bought trackers use.
// Sending more often does not make it found sooner, and uses more power.
#define SEND_EVERY_MS 2000

// 1 lets the small light blink once every ten seconds, to show the tag is alive. 0 keeps it dark.
#define SHOW_LIGHT 1

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
