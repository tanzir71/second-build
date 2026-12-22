# Slide Key

A clicker for your slides. Press the button on the board: next slide. No receiver to plug in and to lose.

![An open laptop that shows a slide with a bar chart. In front of it lies a small ESP32 board on a short cable to a white power bank. Blue arcs go from the board towards the laptop.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: 20 minutes. Version 0.1. No soldering.

## Why

A clicker lets you stand away from the laptop while you present. The ones in shops need a small receiver in a USB socket. The receiver gets lost, and many laptops and all tablets have no socket for it.

An ESP32 board has Bluetooth and a button. With this program, a computer sees it as a wireless keyboard that has three keys. Nothing is installed on the computer, so it also works on the one in the meeting room.

## What it does

- A short press of BOOT is the right arrow key: the next slide.
- A long press, half a second, is the left arrow key: one slide back. The light comes on when you have held long enough.
- A very long press, two seconds, is the letter B: a black screen, and B again brings the slide back. The light flickers when you have held long enough.
- Works with PowerPoint, Google Slides, Keynote, LibreOffice and PDF viewers, on a computer, a tablet or a phone.
- Pairs once and connects again by itself.
- You choose other keys in config.h: page down and page up, space, Enter or Esc.

## What it cannot do

- It is a bare board in your hand, not a moulded clicker. A rubber band holds it on a power bank.
- It reaches about 10 metres in a room. A wall or a crowd makes that less.
- It has no laser pointer.
- One computer at a time.
- The press is sent when you let go of the button, not when you push it down.
- The program fills 86 % of the board's space. It fits with the setting the Arduino IDE starts with.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- It pairs with no number to type. While no computer is connected, anyone within a few metres can pair with it. It can only ever press the three keys you chose.
- Before you give the board away, remove it from the Bluetooth list of your computer.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins | 1 | $4 to $7 | The cheapest ESP32 board with a USB socket. Pins fitted or not: this project uses none of them. | Any other board with the plain ESP32 chip, such as the 38 pin one. |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 | $0 to $2 | Most of these boards take micro USB. It has to carry data for the first step. Many cables only charge. |  |
| Phone charger or power bank, 5 V | 1 | $0 to $3 | Any old one. The board takes very little. | A USB socket on the computer itself. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a computer, tablet or phone with Bluetooth.

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/slide_key/slide_key.ino, pick "ESP32 Dev Module" and press Upload.

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** The small light on the board blinks slowly: it is waiting for a computer.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Pair it with your computer

About 3 minutes.

1. On the computer, open the Bluetooth settings and choose to add a device.
2. Pick "Slide Key". There is no number to type.

**Check:** The computer lists Slide Key as a keyboard. The small light on the board stops blinking.

"Slide Key" does not show up: move the board closer. If a phone or another computer paired with it before, switch Bluetooth off on that one.

### 3. Try the three presses

About 4 minutes.

1. Open any slides and start the show.
2. Press BOOT and let go at once.
3. Hold BOOT until the light comes on, then let go.
4. Hold BOOT until the light flickers, then let go. Do it once more.

![An open laptop that shows a slide with a bar chart. In front of it lies a small ESP32 board on a short cable to a white power bank. Blue arcs go from the board towards the laptop.](images/hero.webp)

**Check:** The show goes one slide on, then one back, then the screen turns black and comes back.

Nothing moves: click once on the slide show, so that it is the window that gets the keys.

### 4. Carry it

About 2 minutes.

1. Plug the board into a power bank with a short cable. Hold the two together with a rubber band, the pins of the board away from your hand.
2. Walk to the far end of the room and press.

**Check:** The slide changes from the far end of the room.

It works near the laptop and not far away: keep the board in sight of the laptop. Your body between the two takes a lot of the signal.

## What the computer sees

The board says it is a keyboard. Windows, macOS, Linux, Android, iOS and ChromeOS all have the driver for that already. Nothing is installed on the computer.

It pairs once. After that the two find each other again by themselves, also after a power cut.

One board talks to one computer at a time. To move it, switch Bluetooth off on the first computer, or remove the board from its list.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Why the press counts when you let go

The board cannot know that a press is short until it ends. So it waits for your finger to lift, and sends the key then.

The light tells you where you are: off is a short press, on is a long one, flickering is a very long one.

## Problems

| What you see | What to do |
| --- | --- |
| "Slide Key" is not in the Bluetooth list | The board has no power, or it is connected to another computer or phone that knows it. Switch Bluetooth off on that one. |
| The computer says "paired" but nothing happens | Remove the device from the Bluetooth list of the computer, then add it again. |
| It stops for a few seconds after a press | You pressed EN, the other button. That one restarts the board. BOOT is the one to press. |
| The power bank switches off after a minute | Some power banks stop when very little is taken from them. Use another one, or a phone charger. |
| One press moves two slides | The button is worn and bounces. In press_logic.h, raise settleMs from 30 to 60. |
| B does not make the screen black | Not every program uses B. In config.h set KEY_FOR_BLACK to the key your program uses. |
| The light keeps blinking although it is paired | The computer's Bluetooth is off, or the board is too far away. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| How the button is read | Passed | 219 checks on a computer: short, long and very long presses, counted presses, a contact that chatters, and the clock running over |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| Pairing with Windows, macOS, Android and iOS, on a real board | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/slide_key/slide_key.ino](firmware/slide_key/slide_key.ino) | The program for the board |
| [firmware/slide_key/config.h](firmware/slide_key/config.h) | The name, the three keys, and how long a long press is |
| [firmware/slide_key/ble_keys.h](firmware/slide_key/ble_keys.h) | The Bluetooth keyboard, media keys and mouse |
| [firmware/slide_key/press_logic.h](firmware/slide_key/press_logic.h) | The rules: how the button is read |
| [test/test_press.cpp](test/test_press.cpp) | 219 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [USB.org, HID Usage Tables](https://usb.org/document-library/hid-usage-tables-15): The number of every key. Bluetooth keyboards use the same table
- [Bluetooth SIG, HID over GATT Profile](https://www.bluetooth.com/specifications/specs/hid-over-gatt-profile-1-0/): How a keyboard or mouse talks over Bluetooth Low Energy
- [Arduino core for the ESP32, Bluetooth Low Energy](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/ble.html): The Bluetooth library that comes with the board's software

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
