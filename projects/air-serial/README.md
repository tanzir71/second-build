# Air Serial

Read and type on another device's serial port from your phone, over Wi-Fi. For a Raspberry Pi with no screen, or a board that sits where no laptop can.

![An ESP32 board on a USB cable to a white charger. Three jumper wires run from its pins to the row of pins on a green single-board computer. A phone shows a page called Air Serial: a dark box with the lines the computer printed, ending in "temp 23.4 C, fan 40 %", and below it a box to type in and a Send button.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $5 to $9 for the board and one pack of jumper wires. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

Many devices have a serial port: two pins on which the device says what it is doing, and takes commands. It is how you find out why a Raspberry Pi does not start, or what your own board prints while it runs in the garden.

The usual tool is a USB adapter and a laptop next to the device. This puts the port on your Wi-Fi. The device stays on its shelf and you read it from where you sit.

It also remembers. The board keeps the last 16,000 letters, so you can open the page after something went wrong and read what the device said before.

## What it does

- Shows what the other device says, as text or as numbers.
- Sends what you type, with the line ending you pick. It also sends bytes you write as hex.
- Keeps the newest 16,384 bytes, also while no page is open.
- Works at thirteen speeds from 300 to 921,600 baud. You change the speed on the page.
- Saves what it heard as a file.
- Can open a plain port for programs such as PuTTY or nc. That is off until you turn it on over USB.
- Sending and changing the speed need a key of six digits.

## What it cannot do

- Only for devices whose serial pins work at 3.3 volts. 5 volts on one of these pins damages the board for good. The chip's own data sheet allows 3.6 volts at most.
- The usual kind of serial only: 8 bits, no parity, one stop bit, and no extra wires that say "wait".
- If the other device sends a lot at high speed, bytes can get lost while the board is busy, and nothing tells you.
- The page asks for new text every 0.7 seconds. It is fine for reading and for sending a line. It is slow for a program that redraws the whole screen.
- It cannot put a new program on the other board. That needs two more wires that this does not have.
- Reading needs no key, and nothing is encrypted.
- Nobody has run it on a real board yet.
- The page is in English only so far.

## Safety

- Join it only to devices that work at 3.3 volts: ESP boards, a Raspberry Pi or Pico, most home routers. Not to a 5 volt Arduino Uno, Nano or Mega.
- Join ground and the two signal wires only. Never join the 3V3 or 5V pins of the two devices. Each keeps its own power.
- A serial port is often a way in with full rights and no password. Anyone on your Wi-Fi with the key can type on it. Use it on a Wi-Fi you trust.
- What a device prints can hold secrets, such as a Wi-Fi password in its start-up lines. The board keeps those lines, and anyone on your Wi-Fi can read them on the page.
- The plain port for programs has no key at all. Leave it off unless you need it, and turn it off again after.
- The key is six digits and the page is not encrypted. It stops family and guests from typing by mistake. It is not a lock against someone who attacks your Wi-Fi.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins, with its pins fitted | 1 | $4 to $7 | Ask the shop if the pins are already soldered on. Most are sold that way. | A 38 pin ESP32 board. Find the pins by the names printed next to them. |
| Jumper wires, socket to socket, 20 cm | 1 pack, 3 used | $0.50 to $1.50 | Also sold as "female to female". A socket on both ends. They fit the pins of the board, and the pins of most small modules. |  |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 | $0 to $2 | Most of these boards take micro USB. It has to carry data for the first step. Many cables only charge. |  |
| Phone charger, 5 V | 1 | $0 to $3 | Any old one. The board takes very little. | A USB socket on a power strip or on your router. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone or a computer to open the page.

## Wiring

### ESP32 board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GND | The other device: GND | black | first |
| GPIO 16 | The other device: TX, the pin it sends on | yellow | printed as RX2. It listens. 3.3 volts only |
| GPIO 17 | The other device: RX, the pin it listens on | green | printed as TX2. It talks |

### ESP32 board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 17 | The same board, for a first try: GPIO 16 of the same board | yellow | from the pin printed TX2 to the pin printed RX2 |

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/air_serial/air_serial.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The things to buy, side by side: an ESP32 board and three jumper wires.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set", a key of six digits, and "speed: 115200 baud".

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Let it hear itself

About 5 minutes.

1. Take one socket-to-socket wire. Push one end onto the pin marked TX2 and the other onto the pin next to it, marked RX2.
2. On a phone on the same Wi-Fi, open http://airserial.local or the number that status showed.
3. Type the key at the bottom of the page. Status shows it.
4. Under Send type hello and tap Send.

**Check:** It says "Sent 6 bytes", and hello appears in the dark box within a second.

"Sent" but nothing in the box: the wire is not on TX2 and RX2. "Wrong key": read the key again from status.

### 4. Join it to the other device

About 10 minutes.

1. Take the wire off. Unplug both devices from their power.
2. Check the voltage of the other device. Its serial pins have to work at 3.3 volts.
3. Join three wires: GND to GND, the board's RX2 to the device's TX, the board's TX2 to the device's RX.
4. Plug both in. On the page pick the speed of the other device and tap "Set the speed". Many devices use 115,200. Older ones use 9,600.
5. Start the other device again, so that it prints its first lines.

![An ESP32 board on a USB cable to a white charger. Three jumper wires run from its pins to the row of pins on a green single-board computer. A phone shows a page called Air Serial: a dark box with the lines the computer printed, ending in "temp 23.4 C, fan 40 %", and below it a box to type in and a Send button.](images/hero.webp)

**Check:** Lines from the device appear in the dark box. Send a command the device knows and its answer appears.

Odd signs: the speed is wrong. Nothing at all: swap the yellow and the green wire at the device. TX of one has to meet RX of the other.

## A Raspberry Pi with no screen

On the Pi's long row of pins, count from the corner of the board: pin 6 is GND, pin 8 is TX and pin 10 is RX. They are the third, fourth and fifth pin of the outer row.

Join the board's GND to pin 6, RX2 to pin 8 and TX2 to pin 10. The Pi's pins work at 3.3 volts.

The first two pins of that row, 2 and 4, carry 5 volts. Keep every wire off them.

The serial console of the Pi has to be switched on: in raspi-config under Interface Options, or with the line enable_uart=1 in config.txt on its card. The speed is 115,200.

We have not tried this with a real Pi yet.

## Use it from a program

Send a line with curl: curl -d "text=status&end=lf&key=123456" http://airserial.local/api/send

end is lf, crlf, cr or none. hex=1b5b41 in place of text sends bytes.

http://airserial.local/log.txt gives the newest 16,384 bytes. http://airserial.local/api/state?from=0 gives them as JSON, with the number of the first byte.

For a program that wants the port itself, send tcp on over USB. Then connect to port 23: nc airserial.local 23. That port has no key.

## The commands over USB

status shows the Wi-Fi, the key, the speed and how much was heard and sent.

speed and a number sets the speed, such as speed 9600. tcp on and tcp off open and close the plain port for programs.

wifi asks for the name and password of your Wi-Fi. restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick air-serial. It shows the lines of a pretend device.

## Problems

| What you see | What to do |
| --- | --- |
| airserial.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| Odd signs, or dots | The speed does not match. Try 115,200, then 9,600, then 57,600 and 38,400. Pick "Show as numbers" to see the bytes as they came. |
| What you send does not appear in the box | The box shows what the other device says. Most devices repeat what they get. Some do not, and then you only see the answer. |
| Your command arrives but the device does nothing | It waits for another line ending. Under "After it" try "Return and new line", then "Return". |
| It says some bytes came too fast and are not shown | The device sent more than 16,384 bytes between two looks of the page. Tap "Save what was heard" for the newest 16,384. |
| Lines are missing in the middle of a long text | The device sends faster than the board can take. Pick a lower speed on both sides, if the device lets you. |
| The device starts again when you join the wires | A wire touched a power pin, or the two grounds were joined last. Unplug both, join GND first, then the other two. |
| PuTTY or nc cannot connect | The plain port is off until you send tcp on over USB. Only one program at a time can use it. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Keeping what was heard, and passing it to the page | Passed | 30 checks on a computer: after 300 pieces of random data the newest 16,384 bytes are there in order, a page that reads in steps gets every byte once, all 256 byte values pass to the page and come back as themselves, and hex that is not hex is refused |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: the lines of a pretend device, shown as text and as numbers. New text is added once, text that names a web tag is shown as plain letters, a gap and a restart are said. Send, hex and the speed send the right request, and none is sent without the key |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On a real board: TX2 joined to RX2, at every speed | Open | Not done yet |
| With a real device, for a day | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/air_serial/air_serial.ino](firmware/air_serial/air_serial.ino) | The program for the board |
| [firmware/air_serial/config.h](firmware/air_serial/config.h) | The two pins, the first speed, and the port for programs |
| [firmware/air_serial/serial_logic.h](firmware/air_serial/serial_logic.h) | The rules: keeping the newest bytes, and passing them to the page |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_serial.cpp](test/test_serial.cpp) | 30 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to socket, 40 pieces](https://othoba.com/20-pcs-male-to-male-male-to-female-female-to-female-jumper-wire-connection-wire-for-breadboard-20-cm-254mm-40pcs-female-female-robotronicsbd-970583) | Tk 160 | Othoba, Bangladesh |

## Sources

- [Pico UART bridge](https://github.com/Noltari/pico-uart-bridge): The idea: a cheap board as a serial adapter. No code was taken from it
- [ESP-IDF, UART](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/peripherals/uart.html): The second serial port of the board, and its pins
- [Espressif, ESP32 data sheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf): The most a pin may get: 3.6 volts
- [Raspberry Pi pinout, UART](https://pinout.xyz/pinout/uart): Where the serial pins of a Raspberry Pi are
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
