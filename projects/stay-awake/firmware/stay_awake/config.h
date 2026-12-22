// Stay Awake settings. Change what you need, then put the program on the board again.
#pragma once

// The name in the Bluetooth list of your computer.
#define BLUETOOTH_NAME "Stay Awake"

// Seconds between two nudges of the pointer. Keep it under the time after which your screen locks.
#define NUDGE_EVERY 50

// It switches itself off after this many hours, so a forgotten board does not keep a computer awake for days. 0: never.
#define STOP_AFTER_HOURS 8

// 1: it starts working as soon as it has power. 0: it waits for a press of the BOOT button.
#define START_ON 1

// The BOOT button on the board switches it on and off. It is GPIO 0 on every ESP32 DevKit.
#define BOOT_BUTTON 0

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
