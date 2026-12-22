// Tag Scan settings. Change what you need, then put the program on the board again.
#pragma once

// The board makes its own small Wi-Fi, so it also works in a car or on a walk.
// Change the password before you use it: the one here is public. At least 8 letters.
#define AP_NAME "TagScan"
#define AP_PASSWORD "trackers-1"

// A tracker that was heard in this many different minutes, and is still here, is flagged.
#define FLAG_AFTER_MINUTES 30

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
