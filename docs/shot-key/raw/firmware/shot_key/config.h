// Shot Key settings. Change what you need, then put the program on the board again.
#pragma once

// The name in the Bluetooth list of your phone.
#define BLUETOOTH_NAME "Shot Key"

// The key that takes the photo. Most camera apps take a photo when the "louder" key is pressed.
// If yours uses "quieter", write shot::QUIETER here.
#define SHUTTER_KEY shot::LOUDER

// A long press, half a second: wait, so you can walk into the picture. Then take a few photos in a row.
#define WAIT_SECONDS 10
#define PHOTOS_AFTER_THE_WAIT 3
#define SECONDS_BETWEEN_THEM 2

// A very long press, two seconds: one photo every few seconds, until you press again.
// It also stops by itself after this many photos, so a forgotten board does not fill your phone. 0: never.
#define SECONDS_BETWEEN_PHOTOS 5
#define STOP_AFTER_PHOTOS 300

// How long the key is held down for one photo, in milliseconds. 30 to 300.
// Shorter if your phone takes a row of photos or a video from one press. Longer if it misses presses.
#define KEY_HELD_FOR 80

// How long a press is "long" and "very long", in milliseconds.
#define LONG_PRESS 500
#define VERY_LONG_PRESS 2000

// The BOOT button on the board is the trigger. It is GPIO 0 on every ESP32 DevKit.
#define BOOT_BUTTON 0

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
