// Net Log settings. Change what you need, then put the program on the board again.
#pragma once

// How often the board checks the internet, in seconds. An outage has to last two checks to count.
#define CHECK_EVERY 30

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
