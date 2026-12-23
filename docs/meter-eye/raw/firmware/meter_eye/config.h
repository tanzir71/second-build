// Meter Eye settings. Change what you need, then put the program on the board again.
// The number of the meter and the price of a unit can also be changed on the page.
#pragma once

// The number printed next to the blinking light on your meter. "1600 imp/kWh" is 1600.
#define BLINKS_FOR_A_UNIT 1600

// Most sensor boards pull their output low when they see light. Set this to 0 if yours does the opposite.
#define LIGHT_IS_LOW 1

// Local time, in minutes ahead of UTC. Bangladesh is 360. India is 330.
#define UTC_OFFSET_MINUTES 360

// The pin that the sensor's DO goes to.
#define PIN_SENSOR 27

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
