// Type Key settings. Change what you need, then put the program on the board again.
#pragma once

// The name in the Bluetooth list of your computer.
#define BLUETOOTH_NAME "Type Key"

// How long the board waits for another press before it types, in milliseconds.
// Shorter feels quicker. Longer is easier on slow fingers.
#define PRESS_GAP 400

// The BOOT button on the board. It is GPIO 0 on every ESP32 DevKit.
#define BOOT_BUTTON 0

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
