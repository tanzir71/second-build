// Login Key settings. There is little to change.
#pragma once

// The small light on the board. It is GPIO 25 on a Raspberry Pi Pico.
#define LIGHT_PIN 25

// How often the button is looked at, in milliseconds.
// Looking at it stops everything else for a few millionths of a second, so do not go below 5.
#define BUTTON_EVERY_MS 10

// How fast the light blinks while a website waits for your press: this long on, this long off.
#define BLINK_MS 150
