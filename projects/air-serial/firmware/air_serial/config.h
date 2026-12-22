// Air Serial settings. Change what you need, then put the program on the board again.
// The Wi-Fi and the speed are set over the USB cable or on the page, not here.
#pragma once

// The two wires to the other device. On the board they are marked RX2 and TX2.
// RX2 listens: join it to the pin the other device sends on (its TX). ONLY 3.3 VOLTS.
// TX2 talks: join it to the pin the other device listens on (its RX).
#define PIN_RX 16
#define PIN_TX 17

// The speed it starts with, until you set another one.
#define FIRST_SPEED 115200

// The port for programs that want the raw bytes, such as PuTTY or nc. It is off until you send "tcp on" over USB.
#define TCP_PORT 23

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
