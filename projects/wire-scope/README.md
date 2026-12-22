# Wire Scope

Shows what up to eight signal wires do, up to a million times a second, on a page on your phone. It reads serial text out of them too.

![An ESP32 board on a USB cable to a white charger. Four jumper wires run from its pins to a small purple sensor board. A phone shows a page called Wire Scope with three lines: an even row of pulses, two bursts of narrow pulses, and one step. Below them it says: channel 2 as text, Wire Scope.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $5 to $10 for the board and two packs of jumper wires. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

When two chips do not talk, you want to see the wires between them. Is there a signal at all? How fast is it? What does it say? The tool for that is a logic analyser.

A small USB logic analyser is the better tool, if you have one: it is faster and it takes 5 volts. This is for the day you have none, and a spare ESP32 board in the drawer. It needs no program on your computer: the picture is on a web page, so a phone is enough.

It is also a good way to learn what a signal is. The board makes a test signal itself, so the first picture needs one wire and nothing else.

## What it does

- Watches up to eight wires at once, from 1,000 up to 1,000,000 looks a second.
- Draws them under each other. You zoom, move along, and tap two places to read the time between them.
- Says for each wire whether it stays high or low, how often it changes, and for an even signal how many times a second it comes and what part of the time it is high.
- Can wait for one wire to go high or low, and start at that moment.
- Reads a wire as serial text at the speed you pick, and shows the text and the bytes as numbers.
- Makes its own test signal on pin D26: a square wave, or a short text.
- Saves a capture as a VCD file, which PulseView, GTKWave and other programs open.

## What it cannot do

- Only for signals of 3.3 volts or less. 5 volts on one of these pins damages the board for good. The chip's own data sheet allows 3.6 volts at most.
- We have not measured how even the looks are, or whether the fastest rate holds on a real board. Nobody has run it on a real board yet.
- It keeps the moments when a wire changed, at most 12,000 of them. Busy wires fill that quickly. Then the capture stops early and the page says so.
- A capture at 200,000 looks a second or more is at most a fifth of a second long, because the board stops all its other work for that time. A slower capture can be ten seconds long.
- It keeps nothing from before the start. With "start when a channel changes", the picture begins at that change.
- A pulse shorter than the time between two looks can be missed. For serial text, look at least four times as often as the baud.
- It reads serial text of the usual kind only: 8 bits, no parity, one stop bit. It does not read I2C or SPI yet. For those, save the file and open it in PulseView.
- The page has no key. Anyone on your Wi-Fi can start a capture and see it.
- The page is in English only so far.

## Safety

- Never join a channel to more than 3.3 volts: not to a 5 volt Arduino, not to 12 volts, not to a motor or a relay coil, and never to mains power. Mains can kill.
- Measure only things that run from USB, a battery or a small low-voltage adapter.
- Join GND to GND first, before any channel wire, and take it off last.
- The channel pins only listen while this program runs. Take all wires off before you put another program on the board: another program may send power out of these pins.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins, with its pins fitted | 1 | $4 to $7 | Ask the shop if the pins are already soldered on. Most are sold that way. | A 38 pin ESP32 board. Find the pins by the names printed next to them. |
| Jumper wires, socket to socket, 20 cm | 1 pack | $0.50 to $1.50 | Also sold as "female to female". A socket on both ends. They fit the pins of the board, and the pins of most small modules. |  |
| Jumper wires, socket to pin, 20 cm | 1 pack | $0.30 to $1 | Also sold as "male to female". The pin end goes into a breadboard, or into a device that has sockets and no pins. | Leaving them out, if everything you measure has pins. |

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
| GND | The thing you measure: its GND, also marked G or minus | black | always, and first |
| GPIO 16 | The thing you measure: the first wire to watch | yellow | channel 1. Printed as RX2 |
| GPIO 17 | The thing you measure: a second wire | green | channel 2. Printed as TX2 |
| GPIO 18 | The thing you measure: a third wire | blue | channel 3. Printed as D18 |
| GPIO 19 | The thing you measure: a fourth wire | orange | channel 4. Printed as D19 |
| GPIO 21 | The thing you measure: a fifth wire | purple | channel 5. Printed as D21 |
| GPIO 22 | The thing you measure: a sixth wire | white | channel 6. Printed as D22 |
| GPIO 23 | The thing you measure: a seventh wire | yellow | channel 7. Printed as D23 |
| GPIO 4 | The thing you measure: an eighth wire | green | channel 8. Printed as D4 |

### ESP32 board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 26 | The same board, for a first try: the pin RX2 of the same board | yellow | printed as D26. It carries the test signal |

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/wire_scope/wire_scope.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The things to buy, side by side: an ESP32 board and six jumper wires in different colours.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set", and a row of eight digits: what the eight channels are right now.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. See the test signal

About 5 minutes.

1. Take one socket-to-socket wire. Push one end onto the pin marked D26 and the other onto the pin marked RX2. They are on opposite sides of the board.
2. On a phone on the same Wi-Fi, open http://wirescope.local or the number that status showed.
3. Under "A signal to try it with" pick the square wave and tap Set.
4. Under Capture pick 100,000 times a second, 100 thousandths of a second, and "1 only". Tap Capture.
5. Tap Zoom in three times. Tap one rising edge and then the next one.

**Check:** The picture shows an even row of pulses. The list says 1,000 a second, 25 % high. Between two edges it says 1 ms.

A flat line, or a few changes with no order: the wire is not on D26 and RX2, or the test signal is off. Tap Set again.

### 4. Read text from the wire

About 5 minutes.

1. Leave the wire where it is. Under "A signal to try it with" pick the text and tap Set.
2. Capture again, with 200 thousandths of a second.
3. Under "Read a channel as serial text" pick channel 1 and 9,600. Tap Read.

**Check:** It shows the words Wire Scope a few times, and the bytes as numbers below.

Odd signs and "a bad end": the speed is not 9,600. No text: the capture was the square wave. Set the text and capture again.

### 5. Measure a real thing

About 10 minutes.

1. Check the voltage first. The thing has to work at 3.3 volts. If it says 5 V next to its power pin, stop here.
2. Take the wire off D26. Join the board's GND to the GND of the thing.
3. Join RX2 to the first wire you want to see, TX2 to the second, and so on down the list.
4. On the page pick as many channels as you joined. A channel with no wire on it shows noise.
5. Tap Capture while the thing is doing its work. If it works in short bursts, pick "When channel 1 goes low" or "goes high" under Start. The board then waits up to ten seconds for it.

![An ESP32 board on a USB cable to a white charger. Four jumper wires run from its pins to a small purple sensor board. A phone shows a page called Wire Scope with three lines: an even row of pulses, two bursts of narrow pulses, and one step. Below them it says: channel 2 as text, Wire Scope.](images/hero.webp)

**Check:** The lines move where the thing sends. Zoom in until you see single pulses.

All lines are flat: GND is not joined, or the thing was idle. "It stopped early": look less often, or at fewer channels.

## Which rate and which length

Look at least four times as often as the signal changes, and ten times if you want to measure its timing.

Serial text at 9,600 baud: 50,000 or 100,000 a second. At 115,200 baud: 500,000 or a million.

A button, a relay or a motion sensor: 1,000 a second, for ten seconds.

I2C at its usual speed changes 200,000 times a second, so look a million times a second. You get a fifth of a second of it, or about 500 bytes, whichever ends first.

The time between two looks: 1,000,000 a second is 1 µs, 100,000 is 10 µs, 1,000 is 1 ms.

## Signals of 5 volts

Shops sell a small board called a logic level converter, with four or eight channels. It goes between a 5 volt thing and a 3.3 volt board.

We have not tried one with Wire Scope. Many are sold without their pins fitted, so ask the shop for one with pins.

## Open the capture on a computer

Tap "Save as a file" under the list. The file is called capture.vcd.

In PulseView, press the small arrow next to Open and choose "Import Value Change Dump data". PulseView can read I2C, SPI and many other signals out of it.

Times in the file are in millionths of a second.

## Use it from a program

A capture is one request. With curl: curl -d "rate=100000&ms=100&mask=3&trig=0" http://wirescope.local/api/capture

mask says which channels: 1 for channel 1, 2 for channel 2, 4 for channel 3 and so on, added up. trig is the channel that starts it, or 0. edge is rise or fall.

http://wirescope.local/api/state gives the capture as JSON. http://wirescope.local/capture.vcd gives the file.

## The commands over USB

status shows the Wi-Fi, the test signal and what the eight channels are right now.

test square, test text and test off set the test signal on pin D26.

wifi asks for the name and password of your Wi-Fi. restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick wire-scope. It shows a capture of three channels: a square wave, a text and a step.

## Problems

| What you see | What to do |
| --- | --- |
| wirescope.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |
| A channel with nothing on it shows random changes | A pin with no wire picks up noise from the air and from the wires next to it. Pick fewer channels, so the empty ones are left out. |
| The page says the channel did not change in 10 seconds | The start you picked never came. Check which wire is on that channel, and whether it rests high or low. Try the other direction. |
| The pulses look uneven where they should be even | The signal is close to the rate you look at. Look at least ten times as often as the signal changes. |
| The text is wrong only at the start | The capture began in the middle of a text. The page leaves that part out when it can tell. Start the capture with "When channel goes low". |
| The page takes long after Capture | A capture of ten seconds takes ten seconds, and waiting for a start can add ten more. The page answers when it is done. |
| The board starts again during a fast capture | That should not happen. Tell us in an issue with the rate and the length you picked. |
| PulseView shows nothing after opening the file | Use the small arrow next to Open and "Import Value Change Dump data", not Open itself. Then zoom to fit. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Captures, measuring, serial text and the file | Passed | 144 checks on a computer: the eight pins are picked out of the chip's word correctly, a capture kept as changes gives back every sample of 20 random signals, a 1,000 a second square wave is measured as 1,000 a second and a quarter high, text is read back at seven speeds from 300 to 115,200 baud and with a sender that is 2 percent off, a capture that begins in the middle of a text loses only the broken part, and the file has the layout the VCD format asks for |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: three channels with a square wave, a text and a step. Zoom, the two marks, no capture yet, a capture that stopped early, a wrong speed and no text. Capture, Read and Set send the right request |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On a real board: is the test signal measured as 1,000 a second? | Open | Not done yet |
| How even the looks are at a million a second | Open | Not done yet |
| The saved file, opened in PulseView | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/wire_scope/wire_scope.ino](firmware/wire_scope/wire_scope.ino) | The program for the board |
| [firmware/wire_scope/config.h](firmware/wire_scope/config.h) | The pins, and how long it waits for a start |
| [firmware/wire_scope/scope_logic.h](firmware/wire_scope/scope_logic.h) | The rules: what a capture is, measuring it, reading text, and the file |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_scope.cpp](test/test_scope.cpp) | 144 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to socket, 40 pieces](https://othoba.com/20-pcs-male-to-male-male-to-female-female-to-female-jumper-wire-connection-wire-for-breadboard-20-cm-254mm-40pcs-female-female-robotronicsbd-970583) | Tk 160 | Othoba, Bangladesh |
| [Jumper wires, socket to pin, 20 pieces](https://store.roboticsbd.com/cables-wire/2640-male-to-female-jumper-wires-20-pcs-20cm-robotics-bangladesh.html) | Tk 55 | RoboticsBD, Bangladesh |

## Sources

- [sigrok-pico](https://github.com/pico-coder/sigrok-pico): The idea: a cheap board as a logic analyser. No code was taken from it
- [Value change dump, the VCD file format](https://en.wikipedia.org/wiki/Value_change_dump): The layout of the file the board saves
- [sigrok, the file formats PulseView reads](https://sigrok.org/wiki/Input_output_formats): That PulseView opens VCD files
- [GTKWave](https://gtkwave.github.io/gtkwave/): Another free program that opens VCD files
- [Espressif, ESP32 data sheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf): The most a pin may get: 3.6 volts
- [ESP-IDF, watchdogs](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/system/wdts.html): Why a capture with everything else stopped has to be short
- [ESP-IDF, GPIO](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/peripherals/gpio.html): Which pins are free to listen on, and reading them all at once
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
