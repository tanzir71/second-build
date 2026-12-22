// Wire Scope settings. The Wi-Fi is set over the USB cable, not here.
#pragma once

// The eight wires it can watch. Do not change these: the program reads all eight in one go, and it
// will not compile if they move. They are the pins RX2, TX2, D18, D19, D21, D22, D23 and D4.
#define PIN_CH1 16
#define PIN_CH2 17
#define PIN_CH3 18
#define PIN_CH4 19
#define PIN_CH5 21
#define PIN_CH6 22
#define PIN_CH7 23
#define PIN_CH8 4

// A signal to try it with: a square wave, or a short text. Join this pin to a channel with one wire.
#define PIN_TEST 26

// How long it waits for the trigger before it gives up, in seconds.
#define TRIGGER_WAIT_S 10

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
