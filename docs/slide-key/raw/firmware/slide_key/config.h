// Slide Key settings. Change what you need, then put the program on the board again.
#pragma once

// The name in the Bluetooth list of your computer.
#define BLUETOOTH_NAME "Slide Key"

// Which keys it presses. Right and left arrow work in PowerPoint, Google Slides, Keynote, LibreOffice and PDF viewers.
// The letter B makes the screen black in most of them, and brings the slide back.
// Other keys you can put here: KEY_PAGE_DOWN, KEY_PAGE_UP, KEY_DOWN, KEY_UP, KEY_SPACE, KEY_ENTER, KEY_ESC.
#define KEY_FOR_NEXT blekeys::KEY_RIGHT
#define KEY_FOR_BACK blekeys::KEY_LEFT
#define KEY_FOR_BLACK blekeys::KEY_B

// How long a press is "long" (one slide back) and "very long" (black screen), in milliseconds.
#define LONG_PRESS 500
#define VERY_LONG_PRESS 2000

// The BOOT button on the board is the clicker. It is GPIO 0 on every ESP32 DevKit.
#define BOOT_BUTTON 0

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
