// Ask Box settings.
// Everything else is set over USB: open the Serial Monitor at 115200 and send "help".
#pragma once

// The board is the small purple ESP32-S3 voice board that has XH-S3E-AI_V1.0 printed on its back.
// Its microphone, amplifier, buttons and light are on the board already. The numbers below are tracks
// of that board, not wires you connect. They come from three public reports by people who have the
// board (see Sources in the guide). We have not measured them ourselves.
#define MIC_WS        4
#define MIC_SCK       5
#define MIC_SD        6
#define AMP_DIN       7
#define AMP_BCLK      15
#define AMP_LRC       16
#define AMP_ON        17   // high = the amplifier is on
#define BTN_TALK      0    // the button marked IO0
#define BTN_LOUDER    40   // the two small buttons on the edge
#define BTN_QUIETER   39
#define PIN_RGB       48   // the light on the board

// Set this to 1 if the light is green while the box listens. Some lights take their colours in another order.
#define LIGHT_RED_AND_GREEN_SWAPPED 0

#define MAX_SECONDS    12   // longest question
#define JAR_MAX        20   // most questions kept for a parent

enum Answer { ANSWERED, NOT_NOW, NO_HELPER };
