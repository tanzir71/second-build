// Speed Log settings. Change what you need, then put the program on the board again.
#pragma once

// How often it tests, in minutes. 2 at the least.
#define TEST_EVERY_MINUTES 30

// How much one test downloads at the most, in bytes. 100000 to 4000000.
// With 1000000 every 30 minutes that is 48 MB a day at the most.
#define TEST_BYTES 1000000

// Connections at once, 1 to 6. More of them can measure a faster line.
// The guide says why, under "What the board cannot measure".
#define CONNECTIONS 4

// Where the test file comes from. Plain http only, not https.
// If the path ends with =, the board adds the number of bytes it wants.
#define TEST_HOST "speed.cloudflare.com"
#define TEST_PATH "/__down?bytes="
#define TEST_PORT 80

// A test below this many percent of the usual speed is called slow.
#define SLOW_BELOW 50

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
