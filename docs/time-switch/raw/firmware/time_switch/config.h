// Time Switch settings. Change what you need, then put the program on the board again.
// The times themselves are set on the page, not here.
#pragma once

// The wire to IN on the relay module.
#define PIN_RELAY 26

// 1 for a relay module that switches on when IN is high: the jumper on H. 0 for one that
// switches on when IN is low. With the wrong value the thing is on when the page says off.
#define RELAY_ON_HIGH 1

// Your time zone, in hours east of Greenwich, until you set another one over USB. Bangladesh is 6.
#define ZONE_HOURS "6"

// Where the board asks for the time. It asks once an hour.
#define TIME_SERVER_1 "pool.ntp.org"
#define TIME_SERVER_2 "time.google.com"

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
