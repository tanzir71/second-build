// Plant Water settings. Change what you need, then put the program on the board again.
// How dry is too dry, and how long the pump runs, are set on the page, not here.
#pragma once

// The yellow wire of the soil sensor. It has to be one of GPIO 32 to 39.
#define PIN_SOIL 34

// The wire to IN on the relay module.
#define PIN_PUMP 26

// 1 for a relay module that switches on when IN is high: the jumper on H. 0 for one that
// switches on when IN is low. With the wrong value the pump runs when it should rest.
#define RELAY_ON_HIGH 1

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
