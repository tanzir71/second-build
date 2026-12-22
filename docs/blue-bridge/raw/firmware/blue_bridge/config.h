// Blue Bridge settings. Change what you need, then put the program on the board again.
// The Wi-Fi and the broker are set over the USB cable, not here.
#pragma once

// The first part of every MQTT topic. A sensor's values go to bluebridge/ and its address.
#define MQTT_TOPIC "bluebridge"

// A sensor's values go to the broker when they come in, but not more often than this, in seconds.
#define SEND_EVERY_S 30

// 1: also tell Home Assistant what each sensor is, so it shows up there by itself. 0: do not.
#define HA_DISCOVERY 1

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
