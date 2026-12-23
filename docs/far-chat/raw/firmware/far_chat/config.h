// Far Chat settings. Change what you need, then put the program on the board again.
#pragma once

// The Wi-Fi the board makes for your phone. The board adds four signs of its own to the name, so that two boards differ.
#define AP_NAME "FarChat"
#define AP_PASSWORD "talk-1234"   // 8 letters or more. Empty ("") makes it open to anyone near you.

// The group word every board starts with. It is public: everybody who has this file knows it.
// Give your boards their own word over USB with: group and then a long word or sentence
#define GROUP_WORD "change this word"

// All boards of a group have to be on the same radio channel, 1 to 13.
#define RADIO_CHANNEL 1

// How many boards may pass a message on, one after the other. 0 to 8.
#define HOPS 4

// 1 makes the boards talk to each other in the long range mode of this chip. We have not tried it.
// Every board of the group needs the same setting.
#define LONG_RANGE 0

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
