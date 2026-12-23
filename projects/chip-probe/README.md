# Chip Probe

Puts programs on other chips from your computer, and lets you stop them and look inside. For chips with an SWD port, such as STM32 boards and the Pico.

![An ESP32-S3 board on a USB cable to a laptop. Three jumper wires run from its pins to the four pins at the end of a small blue board. The laptop shows a terminal: OpenOCD finds the chip, then says Programming Finished and Verified OK.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $8 to $13 for the board and a pack of jumper wires. The cables are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

A bare chip is hard to reach. A debug probe is the small tool that goes between your computer and the chip. With it you put a program on the chip, stop it at any line, and read its memory.

Most Arm chips talk to a probe over two wires. The method is called SWD. STM32 boards, the Raspberry Pi Pico and nRF52 boards all have it.

A bought probe is the better tool, if you have one: it is faster, and it has been tried on thousands of chips. This is for the day you have none, and an ESP32-S3 board in the drawer. It speaks CMSIS-DAP, the open language that OpenOCD, pyOCD and probe-rs all know, so it needs no driver.

## What it does

- Shows up on your computer as a CMSIS-DAP probe. Windows, Linux and macOS need no driver for it.
- Carries out what a debug program asks over SWD: reading and writing the registers and the memory of the chip, one value at a time or in blocks.
- Pulls the reset wire of the chip when the program asks.
- Is a USB serial port too, joined to two pins. You read what the chip prints over the same cable.
- Finds a chip by itself. Type look in the Serial Monitor and it says which chip is on the wires, with no other program.
- Wakes a chip that sleeps until it is called, the way a Raspberry Pi Pico needs.
- Shows its state with the light on the board: blue for ready, green while a chip answers, red when none does.

## What it cannot do

- Nobody has run it on a real board yet. We have not seen it put a program on a real chip.
- Only for chips that work at 3.3 volts. The pins of the board take 3.3 volts at most: a 5 volt chip would damage it, and a 1.8 volt chip will not understand it.
- SWD only. It has no JTAG, so it is not for ESP32 boards, or for old chips that have JTAG alone.
- It is slow. Each message takes about two thousandths of a second, so a large program takes a while. We have not measured it.
- It sends one message at a time, in the older way that needs no driver. The faster way of newer probes is not built.
- It has no trace output (SWO).
- The clock is held to 2 million a second. With jumper wires of 20 cm, 1 million or less is safer.
- The serial port does 8 bits, no parity and one stop bit only.
- Not every ESP32-S3 board will do. The USB socket has to go straight to the chip.

## Safety

- Join GND to GND first, before any other wire, and take it off last.
- Never join the probe to a chip that runs on more than 3.3 volts, or to anything joined to mains power. Mains can kill.
- Give the chip its own power, from its own USB cable or battery. Do not join the 3V3 pins of the two boards: two power sources would work against each other.
- A probe can erase a chip. Check which board is on the wires before you tell a program to write.
- Some chips are locked against reading. Unlocking such a chip erases it. That is the rule of the chip, not of the probe.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32-S3 DevKitC-1 board, with its pins fitted | 1 | $7 to $11 | Take the kind with two USB sockets, marked USB and UART (or COM). They are sold with the pins already on. | Another ESP32-S3 board whose USB socket goes straight to the chip. The notes say what changes. |
| Jumper wires, socket to socket, 20 cm | 1 pack | $0.50 to $1.50 | Also sold as "female to female". A socket on both ends. They fit the pins of the board, and the pins of most small boards. |  |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1, better 2 | $0 to $2 | Most of these boards take USB-C. It has to carry data. Many cables only charge. |  |

Tools: A computer with the Arduino IDE, once, to put the program on the board, openOCD or another debug program on the same computer, for the real work.

## Wiring

### ESP32-S3 board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GND | The board with the chip you work on: its GND | black | always, and first |
| GPIO 4 | The board with the chip you work on: SWCLK, also printed CLK, SWC or PA14 | yellow | the clock. Printed as 4 |
| GPIO 5 | The board with the chip you work on: SWDIO, also printed DIO, SWD, SWIO or PA13 | green | the data. Printed as 5 |
| GPIO 6 | The board with the chip you work on: its reset pin, printed RST, NRST, R or RUN | orange | only if your debug program wants a reset wire. Printed as 6 |
| GPIO 17 | The board with the chip you work on: its RX pin | blue | only for the serial port. Printed as 17 |
| GPIO 18 | The board with the chip you work on: its TX pin | white | only for the serial port. Printed as 18 |

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Put the USB cable in the socket of the board marked UART. Some boards say COM.
3. Open firmware/chip_probe/chip_probe.ino and pick the board "ESP32S3 Dev Module".
4. In the Tools menu set USB Mode to "USB-OTG (TinyUSB)". Then press Upload.
5. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The things to buy, side by side: an ESP32-S3 board with two USB sockets, and five jumper wires in different colours.](images/exploded.webp)

**Check:** It answers "Chip Probe 0.1" and "USB socket: NOT joined".

The upload stops with a line about USB Mode: the setting in the Tools menu is still the other one. Change it and upload again. The upload fails: hold the BOOT button on the board while it says Connecting.

### 2. Find the chip

About 10 minutes.

1. Take the power off the board with the chip.
2. Join GND of the probe to GND of that board. Then pin 4 to its SWCLK pin, and pin 5 to its SWDIO pin.
3. On an STM32 "Blue Pill" these are the four pins at the short end. They are marked 3V3, DIO, CLK and GND. Leave 3V3 free.
4. Give that board its own power again, with its own USB cable.
5. In the Serial Monitor type: look

![An ESP32-S3 board on a USB cable to a laptop. Three jumper wires run from its pins to the four pins at the end of a small blue board. The laptop shows a terminal: OpenOCD finds the chip, then says Programming Finished and Verified OK.](images/hero.webp)

**Check:** It says "Found a chip", gives its number, and says what kind of chip that is.

"No chip answered": the clock wire and the data wire are swapped, GND is not joined, or the chip has no power. Some programs switch the two debug pins off. Then hold the reset button of that board while you type look. That helps on many chips, not on all.

### 3. Use it from your computer

About 15 minutes.

1. Put a second USB cable in the socket of the probe marked USB. The first cable can stay.
2. Type status again. It now says "USB socket: joined to a computer", and the light is blue.
3. Install OpenOCD. On Windows the xPack build is the easy one. On Linux it is in the package list.
4. In a terminal, run it with the file for your chip. For a Blue Pill: openocd -f interface/cmsis-dap.cfg -f target/stm32f1x.cfg -c "adapter speed 1000"

**Check:** OpenOCD prints "CMSIS-DAP: SWD supported", then the number of the chip after "SWD DPIDR", and waits. The light on the probe turns green.

"unable to find a matching CMSIS-DAP device": the cable is in the UART socket and not the USB one, or it only charges. On Linux, try once with sudo. If that works, your user needs a rule file for the probe.

### 4. Put a program on the chip

About 5 minutes.

1. Stop OpenOCD with Ctrl and C.
2. Have the program file ready that your build tool made. It ends in .elf or .hex.
3. Run OpenOCD again with one more part at the end: -c "program blink.elf verify reset exit"

**Check:** It prints "Programming Finished" and "Verified OK". The chip starts the new program.

It stops part of the way: make the clock slower, with "adapter speed 200". Shorter wires help too.

### 5. Read what the chip prints

About 5 minutes.

1. Join pin 18 of the probe to the TX pin of the board with the chip, and pin 17 to its RX pin.
2. Your computer has a new serial port since the second cable went in. Open it in the Serial Monitor, or in any terminal program, at the speed your chip uses.

**Check:** The text that your chip prints shows up.

Nothing, or odd signs: TX and RX are swapped, or the speed is not the one the chip uses.

## Which file for which chip

OpenOCD has a file for each family of chips, in its folder called target.

STM32F103 "Blue Pill": target/stm32f1x.cfg. STM32F4: target/stm32f4x.cfg. Raspberry Pi Pico: target/rp2040.cfg. nRF52: target/nrf52.cfg.

The first file is always interface/cmsis-dap.cfg. It names the language of the probe.

## Stop the chip and look inside

While OpenOCD runs, it waits on port 3333 for a debugger.

Start arm-none-eabi-gdb with your .elf file and type: target extended-remote localhost:3333

Then type: monitor reset halt. The chip stops at its first line. break, step and print work from there.

## How fast

The clock is what the debug program asks for, up to MAX_CLOCK_HZ in config.h.

OpenOCD counts in thousands: adapter speed 1000 is one million a second. Start there. Go down to 200 if transfers fail.

A faster clock helps little. The time goes into the messages over USB.

## Other boards as the probe

Any ESP32-S3 board works if its USB socket goes straight to the chip. A board with one socket goes into upload mode when you hold BOOT while you plug it in. status and look then need a USB serial adapter on the pins marked TX and RX.

The plain ESP32 board of our other projects will not do. Its chip has no USB of its own.

## The commands over the UART socket

status shows whether a computer and a debug program are there, the clock, and how many transfers went well.

look searches for a chip on the wires and says what it is.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Problems

| What you see | What to do |
| --- | --- |
| The computer does not see the probe at all | The socket marked USB is for the work. The one marked UART is for putting the program on, and for status and look. Try another cable: many only charge. |
| OpenOCD finds the probe and then says it cannot read from the chip | Close OpenOCD and type look in the Serial Monitor. That checks the wires without OpenOCD. |
| look finds the chip and OpenOCD does not | The file for the chip is the wrong one, or the clock is too fast. Add -c "adapter speed 200". |
| The light is red | The last message to the chip got no good answer. It turns green again with the next good one. |
| The light stays dark | Your board has its light on another pin. Set PIN_RGB to 38 in config.h. The probe works without the light. |
| A Raspberry Pi Pico is not found | Its three debug pins are at the end away from the USB socket, and many Picos are sold with no pins there. Use target/rp2040.cfg and a new OpenOCD: old ones cannot wake a Pico. |
| The serial port is there and no text comes | The program that opens the port has to switch on the line called DTR. Most terminal programs do. The Arduino Serial Monitor does. |
| pyOCD or probe-rs does not list the probe | They look for the word CMSIS-DAP in its name. Check USB_NAME in config.h. We have not tried these two programs yet. |
| The chip acts oddly while the probe is joined and idle | It should not: the probe lets go of all three wires when no program uses it. Tell us in an issue. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The commands, and the two-wire talk with the chip | Passed | 208 checks on a computer, against a pretend chip that follows the Arm rules bit by bit: the probe wakes it and reads its number, writes and reads memory one value at a time and in blocks, puts values that arrive one transfer late in the right place, tries again when the chip says wait and stops when told to, reports a fault and clears it, notices damaged data and a missing chip, stays in step at all four changeover timings, wakes a sleeping Pico by itself and the way OpenOCD does it, and touches nothing outside a message in 6,000 random ones |
| The firmware compiles | Passed | For the ESP32-S3 DevKitC-1 with USB mode set to OTG, with version 2.0.17 of the esp32 core |
| On a real board: does look find a Blue Pill? | Open | Not done yet |
| OpenOCD puts a program on a real chip, and it runs | Open | Not done yet |
| A Raspberry Pi Pico as the chip | Open | Not done yet |
| pyOCD and probe-rs | Open | Not done yet |
| How fast it is | Open | Not done yet |
| The serial port, both ways | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/chip_probe/chip_probe.ino](firmware/chip_probe/chip_probe.ino) | The program for the board |
| [firmware/chip_probe/config.h](firmware/chip_probe/config.h) | The pins, the top speed and the name over USB |
| [firmware/chip_probe/dap_logic.h](firmware/chip_probe/dap_logic.h) | The rules: the commands of a debug program, and the two-wire talk with the chip |
| [test/test_dap.cpp](test/test_dap.cpp) | The checks, with a pretend chip |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32-S3 DevKitC-1 N16R8, two USB sockets](https://techshopbd.com/product/esp32-s3-devkitc1-n16r8-development-board-dual-usb-type-c) | Tk 940 | TechShop BD, Bangladesh |
| [Jumper wires, socket to socket, 40 pieces](https://othoba.com/20-pcs-male-to-male-male-to-female-female-to-female-jumper-wire-connection-wire-for-breadboard-20-cm-254mm-40pcs-female-female-robotronicsbd-970583) | Tk 160 | Othoba, Bangladesh |

## Sources

- [CMSIS-DAP, the commands of a debug probe](https://arm-software.github.io/CMSIS-DAP/latest/): What each command has to do, and what the probe answers. The code is our own
- [Arm Debug Interface, version 5.2](https://developer.arm.com/documentation/ihi0031/latest/): The two-wire protocol, and how a sleeping chip is woken
- [Raspberry Pi Debug Probe](https://github.com/raspberrypi/debugprobe): The idea: a cheap board as a probe with a serial port. No code was taken from it
- [OpenOCD, the user's guide](https://openocd.org/doc/html/index.html): The commands in the build steps
- [OpenOCD for Windows, the xPack build](https://xpack-dev-tools.github.io/openocd-xpack/): Where to get OpenOCD on Windows
- [Raspberry Pi RP2040 data sheet](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf): The number that picks the first core of a Pico
- [Arduino core for the ESP32, USB](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/usb.html): Making the board a USB device
- [ESP32-S3-DevKitC-1, the board](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/hw-reference/esp32s3/user-guide-devkitc-1.html): Which pin is where, and which pins are free

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
