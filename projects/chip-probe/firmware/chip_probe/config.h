// Chip Probe settings. Change what you need, then put the program on the board again.
#pragma once

// The two wires to the chip you work on, and its reset wire.
// On the board they are printed as 4, 5 and 6.
#define PIN_SWCLK 4
#define PIN_SWDIO 5
#define PIN_RESET 6

// The serial wires, if you use them. TX of the probe goes to RX of the chip, and RX to TX.
// On the board they are printed as 17 and 18.
#define PIN_UART_TX 17
#define PIN_UART_RX 18

// The fastest clock the probe gives, whatever the computer asks for.
// Long jumper wires want it slow. 1000000 is one million a second.
#define MAX_CLOCK_HZ 2000000

// The speed of the serial wires until a program on the computer picks another.
#define UART_BAUD 115200

// The name the computer sees. Debug programs find the probe by the word CMSIS-DAP in it, so leave that word in.
#define USB_NAME "Chip Probe CMSIS-DAP"

// The coloured light on the board. It is GPIO 48 on most ESP32-S3 DevKitC-1 boards, and GPIO 38 on some newer ones.
#define PIN_RGB 48
