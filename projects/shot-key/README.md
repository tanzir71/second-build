# Shot Key

A wireless camera button for your phone. One press: a photo. A long press: ten seconds to walk into the picture, then three photos.

![A phone stands upright on a small stand and shows its camera, with four people in the picture. In front of it lies a small ESP32 board on a short cable to a white power bank. Blue arcs go from the board towards the phone.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the power bank are in a drawer. Time: 20 minutes. Version 0.1. No soldering.

## Why

A photo with everyone in it needs someone to press the button. The timer in the phone gives you one photo. Then someone walks back to the phone, and somebody had their eyes closed.

Shops sell small Bluetooth camera buttons for this. They do one thing: one press, one photo. Their coin cell is empty on the day you need it.

An ESP32 board has Bluetooth and a button. With this program it is that camera button, and it can do two things more: wait and then take a few photos in a row, and take one photo every few seconds until you stop it.

## What it does

- A short press of BOOT: one photo, now.
- A long press, half a second: it waits ten seconds, then takes three photos, two seconds apart. While it waits, the light blinks once a second, and fast for the last three seconds.
- A very long press, two seconds: one photo every five seconds. It stops at the next press, or by itself after 300 photos.
- Any press stops what is running. That press takes no photo.
- The phone sees a remote control with two buttons, louder and quieter. The camera app of an iPhone takes a photo when a volume button is pressed, and so does the camera app of most Android phones. No app is installed.
- It tells the phone it is a remote, not a keyboard. A phone hides the keys on its screen while a keyboard is connected. With a remote it has no reason to.
- When the phone goes out of reach, everything stops. A press that could not be sent is dropped, so no photo comes later as a surprise.
- You set the numbers in config.h: the wait, how many photos, and the seconds between them.

## What it cannot do

- The camera app has to be open and in front. With any other app in front, a press makes the phone louder.
- Some camera apps use the volume keys to zoom. Then you change one setting in the camera app. The guide says where.
- The board does not know if the phone took the photo. It sends the press and counts it.
- A camera that is slow, in the dark for example, can miss a photo when they are two seconds apart. Give it more seconds in config.h.
- It is a bare board in your hand, not a moulded button. A rubber band holds it on a power bank.
- It reaches about 10 metres in a room. A wall or a crowd makes that less.
- One phone at a time.
- The press is sent when you let go of the button, not when you push it down.
- The program fills 86 % of the board's space. It fits with the setting the Arduino IDE starts with.
- Nobody has run it on a real board or tried it with a real phone yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- It pairs with no number to type. While no phone is connected, anyone within a few metres can pair with it. It can only ever press louder or quieter.
- A phone that takes a photo every few seconds also takes photos of people who did not ask for one. Tell the people in the room that it is running.
- Before you give the board away, remove it from the Bluetooth list of your phone.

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
| Power bank or phone charger, 5 V | 1 | $0 to $3 | Any old one. The board takes very little. | A USB socket on a laptop. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone with Bluetooth and a camera, something to lean the phone on: a stand, a tripod or a stack of books.

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/shot_key/shot_key.ino, pick "ESP32 Dev Module" and press Upload.

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** The small light on the board blinks slowly: it is waiting for a phone.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Pair it with your phone

About 3 minutes.

1. On the phone, open the Bluetooth settings.
2. Pick "Shot Key" from the devices it finds. There is no number to type. If the phone asks whether to pair, say yes.

**Check:** The phone lists Shot Key as connected. The small light on the board stops blinking.

"Shot Key" does not show up: move the board closer. If another phone paired with it before, switch Bluetooth off on that one.

### 3. Take one photo

About 4 minutes.

1. Open the camera app on the phone.
2. Press BOOT on the board and let go at once.

![A phone stands upright on a small stand and shows its camera, with four people in the picture. In front of it lies a small ESP32 board on a short cable to a white power bank. Blue arcs go from the board towards the phone.](images/hero.webp)

**Check:** The phone takes one photo. The light on the board flashes once.

The phone gets louder or zooms, and takes no photo: the camera app uses the volume keys for something else. Open the settings of the camera app and set the volume keys to take a photo. On a Pixel look for "Volume key action". On a Samsung look for "Shooting methods", then "Press Volume buttons to".

### 4. Walk into the picture

About 5 minutes.

1. Lean the phone on something, with the camera towards the room.
2. Hold BOOT until the light comes on, then let go. Walk into the picture. The light blinks once a second, and fast for the last three seconds.
3. For a photo every five seconds: hold BOOT until the light flickers, then let go. Press BOOT once to stop.

**Check:** Ten seconds after the long press the phone takes three photos, two seconds apart. After the very long press it takes one every five seconds, until you press.

A photo of the three is missing: the camera was still busy with the one before. In config.h raise SECONDS_BETWEEN_THEM from 2 to 4 and put the program on the board again.

## What the phone sees

The board says it is a remote control with two buttons, louder and quieter. Android and iOS have the driver for that already. Nothing is installed on the phone.

It pairs once. After that the two find each other again by themselves, also after a power cut.

One board talks to one phone at a time. To move it, switch Bluetooth off on the first phone, or remove the board from its list.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Why a volume button

A camera app takes a photo when a volume key is pressed. The buttons on a headphone cable work that way, and so do the small Bluetooth camera buttons from a shop.

So the board does not need to know anything about your camera app. It also means the board can do nothing else on your phone: it cannot type, open or read anything.

## Why the press counts when you let go

The board cannot know that a press is short until it ends. So it waits for your finger to lift, and sends the photo then.

The light tells you where you are: off is a short press, on is a long one, flickering is a very long one.

## What happens when the phone is gone

If the phone goes out of reach or its Bluetooth goes off, the board stops what it was doing. It does not go on when the phone is back.

A press with no phone connected is dropped. So a photo never comes minutes later, when nobody expects it.

## Problems

| What you see | What to do |
| --- | --- |
| "Shot Key" is not in the Bluetooth list | The board has no power, or it is connected to another phone that knows it. Switch Bluetooth off on that one. |
| The phone says "connected" but a press does nothing | Remove Shot Key from the Bluetooth list of the phone, then add it again. |
| The phone gets louder and takes no photo | The camera app is not the app in front. Or it uses the volume keys for the volume: change that in the settings of the camera app. |
| The camera zooms | In the settings of the camera app, set the volume keys to take a photo. On a Pixel: "Volume key action". On a Samsung: "Shooting methods", then "Press Volume buttons to". |
| One press takes a row of photos, or starts a video | The phone took the press for a hold. In config.h lower KEY_HELD_FOR from 80 to 40. |
| Some presses take no photo | The phone needs a longer press. In config.h raise KEY_HELD_FOR from 80 to 150. If the camera is slow, press less often. |
| Only the quieter key takes a photo on your phone | In config.h set SHUTTER_KEY to shot::QUIETER. |
| A press does nothing, and the light blinks slowly | No phone is connected. The press is dropped and not kept for later. Wait until the light stops blinking. |
| It stopped in the middle of a row of photos | The phone went out of reach for a moment, or the button was touched. Both stop it. Start again. |
| The photo comes when you let go, not when you press | That is how it works. The board cannot know that a press is short until it ends. |
| It stops for a few seconds after a press | You pressed EN, the other button. That one restarts the board. BOOT is the one to press. |
| The power bank switches off after a minute | Some power banks stop when very little is taken from them. Use another one, or a phone charger. |
| The light keeps blinking although it is paired | The phone's Bluetooth is off, or the board is too far away. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| What the board sends to the phone, and when | Passed | 186 checks on a computer, with a pretend finger and a pretend phone: one photo, the wait and the row of photos, one photo every few seconds for 25 minutes, a press that stops it, a phone that goes away in the middle, a board that was held up, the clock running over, and the light. 400 runs with random presses gave the same as a second way to work it out. Three rules were broken on purpose, and the checks noticed each time |
| What the phone is told the board is | Passed | A check reads the description the phone gets: one remote control, two buttons, louder and quieter, and no keyboard |
| How the button is read | Passed | 219 checks on a computer: short, long and very long presses, counted presses, a contact that chatters, and the clock running over |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| Pairing and taking photos with a real phone, Android and iPhone | Open | Not done yet |
| That the keys on the phone's screen stay while it is connected | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/shot_key/shot_key.ino](firmware/shot_key/shot_key.ino) | The program for the board |
| [firmware/shot_key/config.h](firmware/shot_key/config.h) | The name, the wait, how many photos, and the seconds between them |
| [firmware/shot_key/ble_shutter.h](firmware/shot_key/ble_shutter.h) | The Bluetooth remote with two buttons |
| [firmware/shot_key/shot_logic.h](firmware/shot_key/shot_logic.h) | The rules: what is sent to the phone, and when |
| [firmware/shot_key/press_logic.h](firmware/shot_key/press_logic.h) | The rules: how the button is read |
| [test/test_shot.cpp](test/test_shot.cpp) | 186 checks of what is sent |
| [test/test_press.cpp](test/test_press.cpp) | 219 checks of the button |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Apple, iPhone camera basics](https://support.apple.com/guide/iphone/camera-basics-iph263472f78/ios): The iPhone camera takes a photo when a volume button is pressed
- [Computerworld, Android camera shortcuts](https://www.computerworld.com/article/1611843/android-camera-shortcuts.html): On Android a volume key takes a photo unless you changed it, and where that setting is on Pixel and Samsung phones
- [T-vK, ESP32 BLE Keyboard](https://github.com/T-vK/ESP32-BLE-Keyboard): The library many people use to make an ESP32 a Bluetooth keyboard. We read how it does it, and wrote a smaller remote with two buttons
- [USB.org, HID Usage Tables](https://usb.org/document-library/hid-usage-tables-15): The numbers of the two buttons, louder and quieter. Bluetooth remotes use the same table
- [Bluetooth SIG, HID over GATT Profile](https://www.bluetooth.com/specifications/specs/hid-over-gatt-profile-1-0/): How a remote with buttons talks over Bluetooth Low Energy
- [Arduino core for the ESP32, Bluetooth Low Energy](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/ble.html): The Bluetooth library that comes with the board's software

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
