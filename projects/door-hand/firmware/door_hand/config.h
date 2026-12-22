// Door Hand settings that depend on how you wired it.
// Everything else is set over USB: open the Serial Monitor at 115200 and send "help".
#pragma once

// Pins on an ESP32 DevKit V1 (30 or 38 pin). Keep in step with wiring.json.
#define PIN_SERVO   18
#define PIN_BUTTON  25   // inside button to GND
#define PIN_BUZZER  26   // active buzzer module
#define PIN_BOLT    32   // reed switch to GND, closed when the lock is locked
#define PIN_DOOR    33   // reed switch to GND, closed when the door is shut
#define PIN_LED     2    // light on the board

// The servo turns 270 degrees for pulses of 500 to 2500 microseconds.
#define SERVO_MIN_US  500
#define SERVO_MAX_US  2500
#define SERVO_DEGREES 270.0f
