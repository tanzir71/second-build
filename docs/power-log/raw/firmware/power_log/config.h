// Power Log settings. Change what you need, then put the program on the board again.
#pragma once

// The board's own Wi-Fi, for phones near it.
// Change the password: this one is printed in a guide that anyone can read.
#define AP_NAME "PowerLog"
#define AP_PASSWORD "cuts-1234"   // 8 letters or more. Empty ("") makes it open to anyone near you.

// How often the board writes "the power is on" into its memory, in seconds.
// A cut's start is right to within this time.
#define SAVE_EVERY 60

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
