# Type Key

Types a text you saved when you press the button: your email address, a greeting, a long command. Up to four texts.

![An open laptop that shows a new message being written. Beside it lies a small ESP32 board on a short USB cable to a white phone charger. Blue arcs go from the board towards the laptop.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

Some lines you type twenty times a day: an email address, a phone number, "Dear Sir or Madam", a long command. Programs that type them for you have to be installed on every computer, and many work computers do not allow that.

A keyboard needs no permission. This board is a Bluetooth keyboard that knows four texts. Press its button once for the first, twice for the second.

## What it does

- Keeps four texts of up to 160 letters each. They stay in the board without power.
- One press of BOOT types text 1. Two presses type text 2, three text 3, four text 4.
- A text can hold Enter and Tab, so it can fill a form with several boxes.
- You set the texts over the USB cable, in the Serial Monitor. The command list shows them.
- Works on any computer, tablet or phone with Bluetooth. Nothing is installed there.
- Types up to 40 letters a second.

## What it cannot do

- Do not keep a password in it. See the safety part.
- It types the letters of a US keyboard. If the computer is set to another keyboard layout, some signs come out wrong. Letters and digits are right on most layouts.
- It cannot type Bangla or letters with accents.
- It types into whatever window is in front. Look before you press.
- It waits 0.4 seconds after your last press, to see whether another one follows.
- The program fills 86 % of the board's space. It fits with the setting the Arduino IDE starts with.
- Nobody has run it on a real board yet.

## Safety

- Do not keep passwords, card numbers or PINs in it. The texts are not hidden inside the board: anyone who holds it can read them with a USB cable, and anyone who presses the button gets them typed.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- It pairs with no number to type. While no computer is connected, anyone within a few metres can pair with it. It can only type the four texts you saved.
- Before you give the board away, remove it from the Bluetooth list of your computer. Clear the four texts too: clear 1 to clear 4.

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
2. Open firmware/type_key/type_key.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: list

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It shows four lines that say "(empty)".

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Save your texts

About 5 minutes.

1. In the Serial Monitor type: set 1 and then your text. For example: set 1 name@example.org
2. For Enter inside a text write \n and for Tab write \t. For example: set 2 Dear Sir or Madam,\n
3. Type: list

**Check:** list shows your texts next to "1 press" and "2 presses".

It says "Not saved": the text is longer than 160 letters, or it has a letter that is not on a US keyboard.

### 3. Pair it with your computer

About 3 minutes.

1. On the computer, open the Bluetooth settings and choose to add a device.
2. Pick "Type Key". There is no number to type.

**Check:** The computer lists Type Key as a keyboard. The small light on the board stops blinking.

"Type Key" does not show up: move the board closer. If a phone or another computer paired with it before, switch Bluetooth off on that one.

### 4. Try it

About 3 minutes.

1. Open a text editor and click into it.
2. Press BOOT once and wait.
3. Press BOOT twice, quickly.

![An open laptop that shows a new message being written. Beside it lies a small ESP32 board on a short USB cable to a white phone charger. Blue arcs go from the board towards the laptop.](images/hero.webp)

**Check:** Text 1 appears, then text 2. Every letter is right.

Some signs are wrong, such as @ or ": the computer is set to another keyboard layout. Add the US layout on the computer, or keep to texts whose signs come out right.

### 5. Put it where your hand finds it

About 2 minutes.

1. Leave the board in a USB socket of the computer or on a charger, in a small plastic box with the button reachable.

**Check:** After the computer was asleep, one press still types.

The first press after a long sleep does nothing: press again. The computer takes a second to connect.

## What the computer sees

The board says it is a keyboard. Windows, macOS, Linux, Android, iOS and ChromeOS all have the driver for that already. Nothing is installed on the computer.

It pairs once. After that the two find each other again by themselves, also after a power cut.

One board talks to one computer at a time. To move it, switch Bluetooth off on the first computer, or remove the board from its list.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Why a keyboard layout matters

A keyboard does not send letters. It sends the number of a key, and whether Shift is held. The computer turns that into a letter with the layout it is set to.

This program uses the numbers of a US keyboard. On a German layout the keys for y and z have swapped places, and on a UK layout the key for @ makes ".

Letters a to z, except y and z on a few layouts, and the digits are safe almost everywhere.

## The commands over USB

list shows the four texts.

set 1 your text saves a text. Use 1 to 4.

clear 1 empties a text.

type 1 types a text after three seconds, without a press.

## Problems

| What you see | What to do |
| --- | --- |
| "Type Key" is not in the Bluetooth list | The board has no power, or it is connected to another computer or phone that knows it. Switch Bluetooth off on that one. |
| The computer says "paired" but nothing happens | Remove the device from the Bluetooth list of the computer, then add it again. |
| It stops for a few seconds after a press | You pressed EN, the other button. That one restarts the board. BOOT is the one to press. |
| It types the wrong text | The presses were too slow or too fast for it. Press at an even pace. In config.h, PRESS_GAP sets how long it waits. |
| Letters are missing in a long text | The computer was busy. In ble_keys.h, raise the delay of 12 to 20. |
| y and z are swapped, or @ is wrong | The computer uses another keyboard layout. See the try-it step. |
| Capital letters come out small | Caps Lock is on at the computer, which turns the letters round. Switch it off. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The key table and the texts | Passed | 473 checks on a computer: every sign on a US keyboard has exactly one key, nothing else has one, Enter and Tab, texts that are too long, and that what list shows can be typed back in |
| How the button is read | Passed | 219 checks on a computer: short, long and very long presses, counted presses, a contact that chatters, and the clock running over |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| Pairing with Windows, macOS, Android and iOS, on a real board | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/type_key/type_key.ino](firmware/type_key/type_key.ino) | The program for the board |
| [firmware/type_key/config.h](firmware/type_key/config.h) | The name, and how long it waits for another press |
| [firmware/type_key/keys_logic.h](firmware/type_key/keys_logic.h) | The rules: which key makes which letter, and what a text may hold |
| [firmware/type_key/ble_keys.h](firmware/type_key/ble_keys.h) | The Bluetooth keyboard, media keys and mouse |
| [firmware/type_key/press_logic.h](firmware/type_key/press_logic.h) | How the button is read |
| [test/test_keys.cpp](test/test_keys.cpp) | 473 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [USB.org, HID Usage Tables](https://usb.org/document-library/hid-usage-tables-15): The number of every key. Bluetooth keyboards use the same table
- [Bluetooth SIG, HID over GATT Profile](https://www.bluetooth.com/specifications/specs/hid-over-gatt-profile-1-0/): How a keyboard or mouse talks over Bluetooth Low Energy
- [Arduino core for the ESP32, Bluetooth Low Energy](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/ble.html): The Bluetooth library that comes with the board's software
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
