# Find Tag

A tracker for your own bag, bike or car. iPhones that pass by report where it is, and only your key can read the answer.

![A small ESP32 board, its light green, on a short cable to a white power bank, with blue arcs going out from it. Next to it a phone stands for any iPhone that passes: it shows nothing and reports where it heard the tag. Behind them an open laptop shows a plain map with one blue dot and the words: Find Tag, my bike, heard 14:02, within 30 m.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and a power bank are in a drawer. Time: one hour. Version 0.1. No soldering.

## Why

Apple's trackers work without GPS and without a SIM card. A tracker only sends a short Bluetooth message. Every iPhone that passes hears it and tells Apple where that was, sealed so that only the owner's key can open it.

Researchers at the Secure Mobile Networking Lab in Darmstadt worked out how this goes, and showed with their project OpenHaystack that a cheap board can join in. Their app needs a Mac.

This is our own small version of the tag. One sketch for the board, one tool for the computer, and no Mac. The board holds only the public half of the key, so a thief who opens it learns nothing.

## What it does

- Sends one Bluetooth message every two seconds, in the format of a Find My tracker that is away from its owner.
- Takes its key over the USB cable and keeps it when the power goes.
- A tool for the computer makes the key pair, and shows what to type into the board.
- The same tool opens location reports and prints the place, the time and a map link.
- The key file has the same three lines as the open tool FindMy.py writes, so the two can share it.
- The board has no Wi-Fi name, no password and no private key in it.

## What it cannot do

- Our part ends at the tag and the key. Fetching the reports from Apple needs an Apple account with two-step sign-in, and one of two free programs by other people: Macless Haystack or FindMy.py. We have not built that part and have not run it.
- Apple does not support any of this. It can change its network, and then the tag is found no more.
- The tag is found only where iPhones pass. In a city that can take minutes. In a village it can take days.
- A report says where the passing phone was. That can be tens of metres from the tag.
- It cannot ring, it cannot point the way for the last metres, and no phone tells you that you left it behind.
- The board is not made for batteries. How long a power bank lasts is not measured, and some power banks switch off because the board takes so little.
- Opening a report is checked against a second program, not yet against a real report from Apple.
- Nobody has run it on a real board yet.

## Safety

- Use it on your own things only. Putting a tracker on a person, or on someone else's bag or car, without their say is a crime in many countries and does harm in all of them.
- It is built to be noticed. The key never changes and the message is the usual one, so apps that look for unwanted trackers, such as AirGuard and our Tag Scan, can see it. We will not take changes that hide it.
- The .keys file is the secret. Whoever has it can read where the tag was. Keep it to yourself, and keep a copy: without it nobody can read the reports, you included.
- The programs that fetch reports sign in to an Apple account. Read their own warnings first. Macless Haystack says that you use it at your own risk.
- If a stolen thing shows up on the map, go to the police with it. Do not go after a thief yourself.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.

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
| Power bank | 1 | $0 to $8 | Any one. A small one is easier to hide in a bag. | A phone charger, for a thing that stays in one place, such as a parked car with a USB socket. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, node on that computer, to make the key, for the reports: an Apple account, and Macless Haystack or FindMy.py.

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/find_tag/find_tag.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It answers "No key yet". The small light on the board blinks fast.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Make a key on the computer

About 5 minutes.

1. Install Node from nodejs.org if the computer has none.
2. Open a terminal in the folder projects/find-tag/tools and run: node keys.mjs new bike
3. Copy the file bike.keys to a second safe place.

**Check:** A file bike.keys is there. The terminal shows a line that starts with the word key, then 40 letters.

"bike.keys is already there": pick another name. The tool never writes over a key.

### 3. Give the key to the board

About 3 minutes.

1. Copy the whole line that starts with key into the Serial Monitor and send it.
2. Type: status

**Check:** It says "Saved", and status says "now: sending, once every two seconds". The light winks once every ten seconds.

"Not saved": the line was cut short, or you gave the private key from the file. Run node keys.mjs show bike.keys and copy the line again.

### 4. See that it is on the air

About 5 minutes.

1. Open an app that lists Bluetooth trackers. AirGuard for Android is free and open. Our own Tag Scan does it too.
2. Hold the phone near the board.

![A small ESP32 board, its light green, on a short cable to a white power bank, with blue arcs going out from it. Next to it a phone stands for any iPhone that passes: it shows nothing and reports where it heard the tag. Behind them an open laptop shows a plain map with one blue dot and the words: Find Tag, my bike, heard 14:02, within 30 m.](images/hero.webp)

**Check:** The app lists a Find My tracker. Where the app shows an address, it is the Bluetooth address that status gave.

Nothing shows: send status and read the line "now". If it says NOT sending, type restart.

### 5. Carry it, then fetch where it was

About 30 minutes.

1. Put the board on a power bank in your bag, in a small box, and go where people are.
2. Set up Macless Haystack or FindMy.py as their own pages say, and give it bike.keys.
3. If your program gives you the raw reports, open them with: node keys.mjs read bike.keys and the report.

**Check:** A place and a time, some minutes to some hours old, where you really were.

No reports: no iPhone has passed the tag yet, or the report has not come through. Give it an hour in a busy place before you look for a fault.

## The commands over USB

status shows the key, the Bluetooth address and whether the tag is sending.

key and an advertisement key saves it and starts sending. clear removes it and makes the tag silent.

restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## The key tool

node keys.mjs new name makes a key pair and writes name.keys.

node keys.mjs show name.keys shows again what to type into the board.

node keys.mjs read name.keys and one or more reports prints the time, the place and a map link for each.

The tool uses nothing but Node itself. It sends nothing anywhere.

## Who can read where the tag is

A passing iPhone seals its position with the public key that the tag sends. Only the private key opens it. That key is in your .keys file and nowhere else.

Apple stores the sealed reports and cannot open them. The phone that made a report does not learn whose tag it was.

Anyone near the tag can see that a tracker is there. That is wanted.

## Why the key never changes

Bought trackers change their key every day, and their makers build the warnings for other people into phones.

A home-made tag has no such agreement with any phone maker. So this one stays easy to spot: the same key and the same address for as long as it runs.

## Problems

| What you see | What to do |
| --- | --- |
| The light blinks fast | The board has no key. Send the line that starts with key. |
| The light blinks slowly | It has a key and is not sending. Type restart. If it stays so, tell us in an issue what status shows. |
| The power bank switches off after a minute | It thinks nothing is plugged in, because the board takes so little. Use a power bank with a mode for small devices, or plug a second small thing into it. |
| "node" is not found | Node is not installed, or the terminal was open before you installed it. Open a new terminal. |
| It says "This report was not made for this key" | The report belongs to another tag, or it was cut when you copied it. A report is 120 letters long. |
| You lost the .keys file | Make a new key and give it to the board. Reports for the old key cannot be opened by anyone. |
| Your own iPhone warns about an unknown tracker | That is the phone doing its job. The tag is yours, so you can ignore it. It also shows that the tag is easy to notice. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Reading a typed key, and the message the tag sends | Passed | 53 checks on a computer: one key in hex and in base64 gives the same bytes, laid out as in the firmware of OpenHaystack, which we read on 23 December 2026. 20,000 keys are sent and put back together, and 300,000 lines of noise are refused |
| The key tool | Passed | 11 checks with Node: the tool and the board build the same message from one key, 300 keys are written and read back, 300 pretend reports are sealed and opened, and 60 reports sealed by a second program, in Python with another library, are all opened |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On a real board: an app that lists trackers sees it | Open | Not done yet |
| A real report from Apple's network, fetched and opened | Open | Not done yet |
| How long a power bank lasts | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/find_tag/find_tag.ino](firmware/find_tag/find_tag.ino) | The program for the board |
| [firmware/find_tag/config.h](firmware/find_tag/config.h) | How often it sends, and the light |
| [firmware/find_tag/find_logic.h](firmware/find_tag/find_logic.h) | The rules: reading a key, and the message the tag sends |
| [tools/keys.mjs](tools/keys.mjs) | The key tool for the computer |
| [test/test_find.cpp](test/test_find.cpp) | 53 checks of the rules |
| [test/test_keys.mjs](test/test_keys.mjs) | 11 checks of the key tool |
| [test/make_reports.py](test/make_reports.py) | The second program that seals pretend reports for the checks |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [OpenHaystack, by the Secure Mobile Networking Lab](https://github.com/seemoo-lab/openhaystack): The message a tag sends, and how its address is made from the key. No code was taken from it
- [Heinrich and others, Who Can Find My Devices?](https://www.petsymposium.org/2021/files/papers/issue3/popets-2021-0045.pdf): How Apple's network finds a device that is offline, and how a report is sealed
- [FindMy, by biemster](https://github.com/biemster/FindMy): The three lines of a .keys file, and the steps to open a report
- [Macless Haystack](https://github.com/dchristl/macless-haystack): One of the two free programs that fetch reports with no Mac
- [AirGuard, by the Secure Mobile Networking Lab](https://github.com/seemoo-lab/AirGuard): A free app that lists trackers near you
- [Apple, what to do if you get an alert that a tracker is with you](https://support.apple.com/en-us/119874): How phones warn about trackers that travel with someone
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
