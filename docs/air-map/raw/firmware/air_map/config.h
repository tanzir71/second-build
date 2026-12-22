// Air Map settings. Change what you need, then put the program on the board again.
#pragma once

// The board's own Wi-Fi, for the phone that reads the page.
// Change the password: this one is printed in a guide that anyone can read.
#define AP_NAME "AirMap"
#define AP_PASSWORD "channels-1"   // 8 letters or more. Empty ("") makes it open to anyone near you.

// How often the board looks again by itself, in seconds. The page can also ask for a look.
#define LOOK_EVERY 120

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
