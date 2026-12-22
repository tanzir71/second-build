// Pond Watch settings that depend on how you wired it.
// Everything you change day to day is on the phone page instead.
#pragma once

// Pins on an ESP32 DevKit V1 (30 or 38 pin). Keep in step with wiring.json.
#define PIN_TEMP     4    // data wire of both temperature probes, 4.7k to 3V3
#define PIN_SDA      21   // clock module
#define PIN_SCL      22
#define PIN_RELAY    26   // relay module IN
#define PIN_LEVEL    27   // float switch to GND
#define PIN_BUZZER   25   // active buzzer module
#define PIN_OXYGEN   34   // optional oxygen board, 0 to 3.0 V
#define PIN_BATTERY  35   // 12 V battery through 100k / 22k
#define PIN_LED      2    // light on the board

// The pump is wired to the relay's NC contact, so it runs when the relay is OFF.
// If the board stops, loses power or restarts, the pump keeps running.
#define RELAY_ACTIVE HIGH // set to LOW if your module switches on with a low signal

// Battery divider: 100k from battery + to the pin, 22k from the pin to GND.
#define BATTERY_RATIO ((100.0f + 22.0f) / 22.0f)
#define BATTERY_LOW_V 11.8f
