# Stay Awake

Keeps a computer from going to sleep while a long copy, download or render runs. It switches itself off after eight hours.

![An open laptop that shows a file copy at 41 percent with about 3 hours left. Beside it lies a small ESP32 board, its light on, on a short USB cable to a white phone charger. Blue arcs go from the board towards the laptop.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: 20 minutes. Version 0.1. No soldering.

## Why

A long copy, a big download or a video render stops when the computer goes to sleep. You can change the sleep setting, and then you forget to change it back and the battery is empty the next day.

This board is a Bluetooth mouse that moves the pointer by one dot and back, every 50 seconds. The computer thinks someone is there. Press the button and it stops. After eight hours it stops by itself.

## What it does

- Moves the pointer one dot to the right and one dot back, every 50 seconds. You do not see it.
- The BOOT button switches it on and off. The light on the board is on while it works.
- Switches itself off after eight hours. You choose the hours in config.h.
- Nothing is installed on the computer, and no setting on it is changed.
- Works on Windows, macOS, Linux and ChromeOS, and on tablets that take a mouse.

## What it cannot do

- A computer that does not sleep does not lock either. See the safety part.
- It does not stop a laptop from sleeping when you close the lid.
- It does not stop a computer that shuts down on an empty battery. Plug the laptop in.
- A few programs count idle time their own way and are not fooled.
- After a power cut it starts again by itself, with a fresh eight hours.
- The program fills 86 % of the board's space. It fits with the setting the Arduino IDE starts with.
- Nobody has run it on a real board yet.

## Safety

- While it runs, the screen does not lock by itself. Anyone who walks past can use the computer. Use it for a job you stay near, and lock the screen yourself when you leave: the job goes on.
- If the computer belongs to your employer or your school, their rules for screen locks are theirs to set. This is not a way around them.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- It pairs with no number to type. While no computer is connected, anyone within a few metres can pair with it. It can only move the pointer by one dot.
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
2. Open firmware/stay_awake/stay_awake.ino, pick "ESP32 Dev Module" and press Upload.

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** The small light on the board blinks slowly: it is on and waits for a computer.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Pair it with your computer

About 3 minutes.

1. On the computer, open the Bluetooth settings and choose to add a device.
2. Pick "Stay Awake". There is no number to type.

**Check:** The computer lists Stay Awake as a mouse. The small light on the board stops blinking.

"Stay Awake" does not show up: move the board closer. If a phone or another computer paired with it before, switch Bluetooth off on that one.

### 3. See that it works

About 6 minutes.

1. Set the computer to switch its screen off after 1 minute.
2. Take your hands off it for three minutes. The light on the board is on.
3. Press BOOT. The light goes off. Wait two minutes more.
4. Set the screen time back to what it was.

![An open laptop that shows a file copy at 41 percent with about 3 hours left. Beside it lies a small ESP32 board, its light on, on a short USB cable to a white phone charger. Blue arcs go from the board towards the laptop.](images/hero.webp)

**Check:** The screen stayed on for the three minutes, and went dark about a minute after you pressed BOOT.

The screen went dark although the light was on: the board is not connected. Look for Stay Awake in the Bluetooth list of the computer.

### 4. Use it

About 1 minutes.

1. Start your long job. Plug the board in, or press BOOT so that its light is on.
2. Press BOOT again when the job is done.

**Check:** The job runs to its end.

The laptop slept anyway: its lid was closed, or its battery ran out.

## What the computer sees

The board says it is a mouse. Windows, macOS, Linux, Android, iOS and ChromeOS all have the driver for that already. Nothing is installed on the computer.

It pairs once. After that the two find each other again by themselves, also after a power cut.

One board talks to one computer at a time. To move it, switch Bluetooth off on the first computer, or remove the board from its list.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Why one dot is enough

A computer goes to sleep when nothing has come from the keyboard or the mouse for some minutes. Any report from a mouse sets that count back to zero.

One dot to the right and one dot back leaves the pointer where it was, so it does not get in the way of your work.

## Problems

| What you see | What to do |
| --- | --- |
| "Stay Awake" is not in the Bluetooth list | The board has no power, or it is connected to another computer or phone that knows it. Switch Bluetooth off on that one. |
| The computer says "paired" but nothing happens | Remove the device from the Bluetooth list of the computer, then add it again. |
| It stops for a few seconds after a press | You pressed EN, the other button. That one restarts the board. BOOT is the one to press. |
| The light blinks instead of staying on | It is on, but no computer is connected. Check Bluetooth on the computer. |
| The pointer jumps where you can see it | It should move by one dot only. If your computer speeds up small moves, set NUDGE_EVERY higher, so that it happens less often. |
| It was off in the morning | The eight hours were over. Set STOP_AFTER_HOURS in config.h. 0 means never. |
| The computer still locks after some minutes | A rule set by whoever looks after the computer locks it whatever the mouse does. Stay Awake cannot change that, and should not. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| When it nudges and when it stops | Passed | 3,611 checks on a computer: nothing while it is off, the first nudge at once and then never more than 50 seconds apart, stopping after the hours are over, and the button |
| How the button is read | Passed | 219 checks on a computer: short, long and very long presses, counted presses, a contact that chatters, and the clock running over |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| Pairing with Windows, macOS, Android and iOS, on a real board | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/stay_awake/stay_awake.ino](firmware/stay_awake/stay_awake.ino) | The program for the board |
| [firmware/stay_awake/config.h](firmware/stay_awake/config.h) | The name, how often it nudges, and after how many hours it stops |
| [firmware/stay_awake/awake_logic.h](firmware/stay_awake/awake_logic.h) | The rules: when it nudges and when it stops |
| [firmware/stay_awake/ble_keys.h](firmware/stay_awake/ble_keys.h) | The Bluetooth keyboard, media keys and mouse |
| [firmware/stay_awake/press_logic.h](firmware/stay_awake/press_logic.h) | How the button is read |
| [test/test_awake.cpp](test/test_awake.cpp) | 3,611 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [USB.org, HID Usage Tables](https://usb.org/document-library/hid-usage-tables-15): The number of every key. Bluetooth keyboards use the same table
- [Bluetooth SIG, HID over GATT Profile](https://www.bluetooth.com/specifications/specs/hid-over-gatt-profile-1-0/): How a keyboard or mouse talks over Bluetooth Low Energy
- [Arduino core for the ESP32, Bluetooth Low Energy](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/ble.html): The Bluetooth library that comes with the board's software

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
