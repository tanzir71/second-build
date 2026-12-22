// Room Tell settings. Change what you need, then put the program on the board again.
// The Wi-Fi and the name of the room are set over the USB cable or on the page, not here.
#pragma once

// A thing you do not follow yet is shown under "Near this board now" only when its signal is at
// least this strong. Held against the board, a tag gives about -40. Across a room, about -70.
#define NEAR_RSSI -55

// The boards tell each other what they hear on this port of your home network, this often, in seconds.
#define SHARE_PORT 47126
#define SHARE_EVERY_S 4

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
