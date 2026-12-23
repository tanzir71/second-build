// Mute Key settings. Most people change nothing here.
// The shortcuts are not in this file: they are set over the serial port and kept on the board.
#pragma once

// The small light on the board. It is GPIO 25 on a Raspberry Pi Pico.
#define LIGHT_PIN 25

// How often the button is looked at, in milliseconds.
// Looking at it stops everything else for a few millionths of a second, so do not go below 5.
#define BUTTON_EVERY_MS 5

// The button down for this long is a hold, in milliseconds.
#define LONG_PRESS_MS 500

// A second press has to start this soon after the first one ended, in milliseconds.
// A lower number makes one press act sooner, and two presses harder to do.
#define SECOND_PRESS_MS 300

// How long the light shows that a shortcut went to the computer, in milliseconds.
#define FLASH_MS 120
