# Tag Scan

Lists the Bluetooth trackers near you, and flags one that stays with you. For your bag, your car, or a flat you just moved into.

![A small ESP32 board, its light on, on a short cable to a white power bank. Behind it lie two small round trackers, one white and one dark, with blue arcs coming from the white one. A phone shows a page that says in red: 1 tracker has stayed, and lists an AirTag at 42 minutes and a Tile at 12 minutes.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

Small trackers are sold to find keys and bags. They are also slipped into other people's bags and cars. Phones warn about some of them, some of the time, and each phone knows its own maker's trackers best.

A tracker has to shout to be found: every two seconds it sends a short Bluetooth message. An ESP32 can hear those. This program knows the marks of the common makers, counts for how many minutes each tracker has been near, and flags one that stays.

It runs on a power bank and makes its own Wi-Fi, so it works in a car or on a walk. It only listens. It sends nothing to any tracker.

## What it does

- Hears trackers on Apple's Find My network, AirTags among them, and Tile, Samsung SmartTag, Google's Find My Device network, Chipolo and Pebblebee.
- Shows for each one how many minutes it was heard in, how strong its signal is, and when it was last heard.
- Flags a tracker that was heard in 30 different minutes and is still here. The light on the board comes on.
- "Very close" means within a step or two. Walk around with the board to find the thing.
- One button empties the list. Press it when you set off, and whatever is on the list half an hour later came along.
- Its page opens on any phone that joins the board's Wi-Fi. No app and no account.
- Keeps nothing when the power goes. The list is in memory only.

## What it cannot do

- A flagged tracker is not proof that someone follows you. It may be yours, your passenger's, or a neighbour's behind a thin wall.
- An Apple tracker that is near its owner sends a different message, and Tag Scan leaves those alone. It hears the ones that are away from their owner, which are the ones that matter here.
- Trackers change their address, some every quarter of an hour, some once a day. After a change Tag Scan sees a new tracker and counts from zero. So it can miss one that a phone would catch.
- It does not hear trackers that use the mobile phone network and GPS. Those send no Bluetooth message.
- It cannot say whose a tracker is, and it cannot make one ring. A phone can: see the note below.
- The marks of each maker come from the open app AirGuard. Makers change them, and then this list is out of date.
- The program is too big for the usual setting of the Arduino IDE. One menu choice in the first step fixes that.
- Nobody has run it on a real board yet. The Wi-Fi and the Bluetooth listening share one radio, and how well that goes has to be seen on a real board.

## Safety

- If you think someone is following you with a tracker, do not go home with it. Go somewhere safe and public, and call the police. Keep the tracker: it carries a serial number that leads to the buyer.
- Tag Scan is a second pair of eyes, not a guarantee. An empty list does not mean that nothing is there.
- Change the Wi-Fi password in config.h before you use it. The one in the file is public. The list says which trackers were near you and when.
- Use it to look after yourself and your own things. It does not find where a tracker's owner is, and it is not a way to watch other people.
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
| Power bank or phone charger, 5 V | 1 | $0 to $3 | A power bank to carry it. Any old charger at home. |  |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone to open the page.

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/tag_scan/config.h and change AP_PASSWORD to a password of your own, 8 letters or more.
3. Open firmware/tag_scan/tag_scan.ino and pick "ESP32 Dev Module".
4. In the Tools menu, set Partition Scheme to "Huge APP (3MB No OTA/1MB SPIFFS)". Then press Upload.
5. Open the Serial Monitor at 115200, with line ending "New Line". Type: list

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It says how many Bluetooth messages it has heard. The number is above zero after a few seconds, in any place where people live.

"Sketch too big": the Partition Scheme is still on its first setting. Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Open its page

About 3 minutes.

1. On your phone, join the Wi-Fi "TagScan" with your password. The phone may say that this Wi-Fi has no internet: stay on it.
2. Open http://192.168.4.1

![A small ESP32 board, its light on, on a short cable to a white power bank. Behind it lie two small round trackers, one white and one dark, with blue arcs coming from the white one. A phone shows a page that says in red: 1 tracker has stayed, and lists an AirTag at 42 minutes and a Tile at 12 minutes.](images/hero.webp)

**Check:** The page says "Listening for" and a count of Bluetooth messages that grows.

The page does not open: the phone went back to your home Wi-Fi or to mobile data. Join TagScan again and switch mobile data off for a moment.

### 3. Try it with a tracker you own

About 20 minutes.

1. Skip this step if you own no tracker.
2. Switch Bluetooth off on the phone that the tracker belongs to, or carry the tracker and the board away from that phone.
3. Wait. Some trackers take a quarter of an hour to notice that their owner is gone.

**Check:** The tracker shows under "Near you now", with the right maker, and "Very close" when you hold it next to the board.

It never shows: its owner's phone is still in range, or its battery is empty.

### 4. Take it along

About 2 minutes.

1. Plug the board into a power bank and put both in your bag or your car, the pins of the board touching no metal.
2. When you set off, press "Empty the list and start again".
3. After half an hour or more, look at the page.

**Check:** Trackers that you passed on the way are under "Heard earlier" with a few minutes each. Anything under "Near you now" with 30 minutes or more came with you.

The power bank switched off on the way: some stop when little is taken from them. Use another one.

## If a tracker is flagged

First rule out your own things and those of the people you live or travel with.

To find it, carry the board around. "Very close" means within a step or two. Look in bags, coat pockets, under car seats and behind number plates.

A phone can make most trackers ring. On Android: Settings, Safety and emergency, Unknown tracker alerts, Scan now. An iPhone warns by itself and offers to play a sound.

The makers' help pages, linked under Sources, show how to switch each tracker off and how to read its serial number.

## How it knows a tracker

Every Bluetooth device sends short messages to say that it is there. Part of each message says who made the device or which service it offers.

Apple's network uses maker number 004C with the bytes 12 19. Tile uses service FEED, Samsung FD5A, Google FEAA with a first byte of 40 or 41, Chipolo FE33 and Pebblebee FA25.

Tag Scan reads only these public messages. It never connects to a tracker.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick tag-scan. It shows four made-up trackers, one of them flagged.

## Problems

| What you see | What to do |
| --- | --- |
| No Bluetooth messages at all after a minute | Unplug the board and plug it in again. If it stays at zero, send list over USB and look for an error above it. |
| The phone keeps leaving the board's Wi-Fi | Phones avoid a Wi-Fi with no internet. Choose "stay connected" when the phone asks, or switch mobile data off while you read the page. |
| The page loads slowly | One radio does both jobs. Wait a few seconds and load again. |
| At home the list is full of trackers | Those are your neighbours' things. Look at the signal: "Further away" is not in your room. |
| A tracker you know is there does not show | It is near its owner's phone, and trackers near their owner are left alone. Or its maker is not one Tag Scan knows. |
| One tracker shows up twice | It changed its address. The older row stops counting and drops off the list after six hours. |
| The light is on | A tracker is flagged. Open the page to see which. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Telling trackers from everything else, and counting their minutes | Passed | 89 checks on a computer: the message of each maker, look-alikes such as beacons and earphones that are not flagged, broken messages, 200,000 messages of random bytes, a full list, and trackers that leave and come back |
| The firmware compiles | Passed | For ESP32 Dev Module with the Huge APP layout, with version 2.0.17 of the esp32 core. It fills half of that space |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: one flagged tracker, one near, two heard earlier, and no sideways scrolling |
| On a real board, next to a real tracker of each maker | Open | Not done yet |
| Its own Wi-Fi and the Bluetooth listening at the same time, on a real board | Open | Not done yet |
| A drive of an hour with a known tracker in the car | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/tag_scan/tag_scan.ino](firmware/tag_scan/tag_scan.ino) | The program for the board |
| [firmware/tag_scan/config.h](firmware/tag_scan/config.h) | The name and password of its Wi-Fi, and after how many minutes it flags |
| [firmware/tag_scan/tag_logic.h](firmware/tag_scan/tag_logic.h) | The rules: which message is a tracker, and how minutes are counted |
| [firmware/tag_scan/page.h](firmware/tag_scan/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page a phone sees |
| [test/test_tags.cpp](test/test_tags.cpp) | 89 checks of the rules |
| [test/state.json](test/state.json) | What the pretend board answers |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [AirGuard, by the Secure Mobile Networking Lab](https://github.com/seemoo-lab/AirGuard): The mark of each maker in a Bluetooth message. The same lab made OpenHaystack
- [IETF draft, Detecting Unwanted Location Trackers](https://datatracker.ietf.org/doc/draft-ietf-dult-accessory-protocol/): What trackers are meant to send so that others can notice them
- [Google, Find My Device network accessory specification](https://developers.google.com/nearby/fast-pair/specifications/extensions/fmdn): The message of trackers on Google's network
- [Apple, what to do if you get an alert that a tracker is with you](https://support.apple.com/en-us/119874): How to find a tracker and switch it off
- [Android Help, Find unknown trackers](https://support.google.com/android/answer/13658562): How an Android phone looks for trackers and makes one ring
- [Espressif, RF coexistence](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/coexist.html): How Wi-Fi and Bluetooth share the one radio of the board

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
