# Room Tell

Tells you which room your keys or your bag are in. One small board in each room, and no server.

![Two small ESP32 boards, each on a USB cable to a white phone charger, with a low white wall between them that stands for two rooms. A blue key tag on a ring lies near the right board, and blue arcs run from the tag to that board, whose light is on. A phone in front shows a page called Room Tell: Bedroom, then Keys are heard by Bedroom loud and Kitchen faint, School bag in the Kitchen, Bike not heard.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $10 to $18 for two boards and one key tag. The cables and chargers are in a drawer. Time: half an hour, then ten minutes for each board after the first. Version 0.1. No soldering.

## Why

Where are my keys? Most of the time the true question is: in which room. The bag, the remote and the cat's collar are the same.

A cheap Bluetooth key tag shouts its name a few times a second. A board in each room hears it at a different loudness. The room that hears it loudest most likely has it.

ESPresense does this well. It needs an MQTT broker, and most people run it with a home server. Ours needs only the boards. They tell each other over your Wi-Fi, and every board shows the whole home on its own page.

## What it does

- Follows up to 8 things you name, by their Bluetooth address.
- Shows for each thing the room it is in, for how long, and how loud each room hears it.
- Says "No board hears it" when a thing was silent for three minutes: it left the home, or its battery is flat.
- Adds a thing when you hold it against any board and tap "Follow it".
- Shares the list between the boards on its own. Name a thing on one board and all know it in a few seconds.
- Does not flip between two rooms. A room has to hear a thing clearly louder before the thing counts as moved.
- Works with one board, as a plain here or not here.
- Gives the same answer as JSON, for your own programs.

## What it cannot do

- Nobody has run it on a real board yet. Choosing the room was tried on a computer with made-up signals. How well it tells real rooms apart is not known yet.
- Loudness is a rough guide. A thing near an open door, or close to the wall of the next room, can show in the wrong room.
- It cannot follow phones, and it cannot follow AirTags or the other trackers of the big brands. Those change their address every few minutes, so that nobody can follow them. The page tells you so when you hold one against a board.
- It tells the room, not the place in the room.
- The boards believe every message on your home network. Anyone on your Wi-Fi could change the list of things. The key protects only the page.
- Up to 8 things and 8 rooms.
- A board that loses power is dropped after a minute and a half. A thing that only this board could hear then shows as not heard.
- We have not tried a real key tag. Some may stop sending while a phone is connected to them.
- It needs the larger program layout, Huge APP, because Wi-Fi and Bluetooth together are big. The guide shows where to set it.
- The page is in English only so far.

## Safety

- Follow your own things only. Tell the people you live with what the boards do: a tag on someone's keys shows when that person is home, and in which room.
- It is made to find things. Do not let it lock or unlock anything, and do not use it as an alarm. A Bluetooth address is easy to copy.
- A thing that is not yours and not held against a board is not looked at.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The key is six digits and the page is not encrypted. It stops family and guests from changing the list by mistake. It is not a lock against someone who attacks your Wi-Fi.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins | 2, one for each room | $8 to $14 | The cheapest ESP32 board with a USB socket. Pins fitted or not: this project uses none of them. Add one for every further room. | One board alone. It then tells you only: here, or not here. |
| Bluetooth key tag with a coin cell | 1 for each thing | $1.50 to $4 | Sold as "iTag" or "anti-lost key finder": a small plastic drop with one button and a key ring. The cheap ones keep one address for ever, which is what this project needs. | A fitness band or a Bluetooth thermometer.<br>Our own Find Tag. Anything that sends Bluetooth and keeps its address. |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 for each board | $0 to $4 | Most of these boards take micro USB. One cable has to carry data, to put the program on. Many cables only charge. |  |
| Phone charger, 5 V | 1 for each board | $0 to $6 | Any old ones. A board takes very little. | A USB socket on a power strip, a television or a router. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone to open the page.

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/room_tell/room_tell.ino and pick "ESP32 Dev Module".
3. In the Tools menu, set Partition Scheme to "Huge APP (3MB No OTA/1MB SPIFFS)". Then press Upload.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The four things you need, side by side: a phone charger, a short USB cable, an ESP32 board and a blue key tag on a ring. You need the first three once for each room.](images/exploded.webp)

**Check:** It answers "room: Room (not named yet" and "Wi-Fi: not set". The small light on the board blinks.

"Sketch too big": the Partition Scheme is still on its first setting. Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page. The small light stops blinking.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Name the room

About 2 minutes.

1. In the Serial Monitor type: room, a space, and the name of the room this board will be in. For example: room Kitchen
2. The board starts again. Type: status

**Check:** status says "room: Kitchen", and the address of its page now ends in roomtell-kitchen.local.

"Not saved": a name is 1 to 15 plain letters, with no accents.

### 4. Add a thing

About 5 minutes.

1. Put the battery in the key tag. Most beep once.
2. On a phone on the same Wi-Fi, open the page address that status showed. Type the key that status showed into the field at the bottom.
3. Hold the tag against the board. Within ten seconds it shows under "Near this board now".
4. Tap "Follow it" and give the thing a name, such as Keys.

![Two small ESP32 boards, each on a USB cable to a white phone charger, with a low white wall between them that stands for two rooms. A blue key tag on a ring lies near the right board, and blue arcs run from the tag to that board, whose light is on. A phone in front shows a page called Room Tell: Bedroom, then Keys are heard by Bedroom loud and Kitchen faint, School bag in the Kitchen, Bike not heard.](images/hero.webp)

**Check:** The thing appears at the top of the page, with the room of this board in large letters.

Nothing shows under "Near this board now": press the button on the tag to wake it. If a phone is paired with the tag, remove the tag from the phone. "Changes its address, cannot be followed": this is a phone or a tracker of a big brand. Use a plain key tag.

### 5. Make the board for the next room

About 10 minutes.

1. Do steps 1 to 3 again with the next board. Give it the name of its own room.
2. Plug each board into a charger in its room. The middle of the room is better than the wall it shares with the next room.
3. Open the page of any one board.

**Check:** The page says "Other boards:" with the name of the other room. The thing you added is on the page of every board.

"No other board heard yet": both boards have to be on the same Wi-Fi, and not on a guest Wi-Fi that keeps devices apart. "Another board has the same room name": give each board its own name.

### 6. Carry the thing to another room

About 5 minutes.

1. Put the tag down in the other room and wait half a minute.
2. Look at the page.

**Check:** The page shows the other room. Under it, both rooms are listed with their signal, and the new room has the number closer to zero.

It stays in the old room: the two boards hear it almost equally loud. Move the boards further apart, away from the wall between the rooms.

## The commands over USB

status shows the room, the Wi-Fi, the address of the page, the key, and how many other boards are heard.

list shows the things and where they are. near shows what is held against this board right now.

add, an address and a name follows a thing. forget and an address stops following it, on every board.

room and a name names the room. wifi asks for the name and password of your Wi-Fi.

clear empties the list on this board. restart starts the board again.

## Where to put the boards

One board in the middle of each room, about table height, not behind metal and not inside a cupboard.

Two boards on the two sides of one wall hear nearly the same. Move them apart.

A board in a hall between rooms helps: a thing in the hall then has a room of its own.

## What can be followed

Cheap key tags, fitness bands, Bluetooth thermometers, and our own Find Tag: they keep one address.

Not phones, not AirTags, not the tags of the big phone makers: they change their address on purpose.

We did not look up what a key tag costs in a shop in Bangladesh. The price in the parts list is what they cost online. Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## For your own programs

The page address with /api/state at the end gives everything as JSON: each thing with its room, how long it has been there, and the signal in every room.

The boards talk to each other in plain text on UDP port 47126 of your home network. A message starts with RT1 and the name of the room. You can change the port in config.h, the same on every board.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick room-tell. It shows the board in the kitchen of a home with three boards.

## Problems

| What you see | What to do |
| --- | --- |
| roomtell-kitchen.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| A thing shows in the wrong room | Look at the signal numbers on its card. If two rooms are within 6 of each other, the thing lies between the boards. Move one board, or accept that this spot is a toss-up. |
| "No board hears it", but the thing is here | Press the button on the tag. If that helps for a while only, change its coin cell. |
| The thing shows "Not heard yet" for ever | The address is wrong, or the tag changed its address. Forget it, hold the tag against a board and follow it again. |
| You named the room again and the page is gone | The address follows the name of the room. A board named Study answers at roomtell-study.local. status shows it. |
| A thing you forgot comes back | A board that was switched off still had it. Forget it again while all boards are on. |
| You want to start again | Type clear on every board, one after the other, while the others are off. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The list of things, and choosing the room | Passed | 83 checks on a computer: two and three pretend boards agree on the list whoever hears whom first, the loudest room wins, a little louder is not enough to move a thing, a room that falls silent loses it, a thing nobody hears shows as not heard after three minutes, and two boards with one name are told so |
| Messages between boards, whole and damaged | Passed | In the same checks: what one board sends another reads back the same, and 200,000 damaged messages never break the list |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: three things in two rooms, a new board with no name, two boards with one name, a thing never heard, and no answer |
| The firmware compiles | Passed | For ESP32 Dev Module with the Huge APP layout, with version 2.0.17 of the esp32 core |
| On two real boards, with a real key tag | Open | Not done yet |
| Which rooms of a real flat it can tell apart | Open | Not done yet |
| A week without stopping | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/room_tell/room_tell.ino](firmware/room_tell/room_tell.ino) | The program for the board |
| [firmware/room_tell/config.h](firmware/room_tell/config.h) | How close a new thing has to be, and the port the boards talk on |
| [firmware/room_tell/room_logic.h](firmware/room_tell/room_logic.h) | The rules: the list of things, the messages between boards, choosing the room |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_room.cpp](test/test_room.cpp) | 83 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [ESPresense](https://espresense.com/): The idea: a board in each room that listens for Bluetooth. No code was taken from it
- [Novel Bits, Bluetooth addresses and privacy](https://novelbits.io/bluetooth-address-privacy-ble/): Which Bluetooth addresses stay the same and which change
- [Espressif, Bluetooth definitions](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/bluetooth/esp_bt_defs.html): How the board tells the kinds of address apart
- [Arduino core for the ESP32, Bluetooth Low Energy](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/ble.html): Listening for Bluetooth messages without connecting
- [Espressif, RF coexistence](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/coexist.html): How Wi-Fi and Bluetooth share the one radio of the board
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
