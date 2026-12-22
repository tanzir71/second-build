# Air Map

Shows which Wi-Fi channels around you are crowded and tells you which one your router should use.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Behind it two home routers with arcs coming out of them. A phone shows a page that says: Move from 6 to 11, with a bar for each channel. The bar for channel 6 is tall and red, the one for 11 is short and green.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

In a block of flats, twenty routers share the same air. Most sit on the channel they came with. When your neighbour's router and yours use the same channel, both get slow, and it feels like a bad internet line.

Your router has a setting for the channel. Which one to pick is different in every room. You need to see what is in the air where your router stands.

Phone apps for this exist, but iPhones are not allowed to scan, and many Android apps are full of adverts. A board can listen for as long as you like and show the answer on a plain page.

## What it does

- Listens for every 2.4 GHz network near it, every two minutes and when you ask.
- Shows a bar for each channel from 1 to 13. The bar counts the networks on the channels next to it too, because they overlap.
- Names the quietest of channels 1, 6 and 11, the three that do not overlap.
- If you tell it which network is yours, it leaves that one out and says whether a move is worth it.
- Lists every network with its channel and signal.
- Makes its own Wi-Fi for your phone. No internet, no app, no account.
- Runs from a power bank, so you can carry it from room to room.

## What it cannot do

- It hears 2.4 GHz only. The 5 GHz band, which most new routers also use, is invisible to it.
- It counts networks, not traffic. A neighbour who streams films all day disturbs you more than three idle routers, and the board cannot tell.
- Things that are not Wi-Fi do not show: microwave ovens, baby monitors, Bluetooth.
- While it listens, about four seconds, the page may stall.
- It only listens. It does not join other networks and it does not change your router. You change the channel yourself in the router's settings.
- The advice is a rule of thumb: strong networks count more than weak ones.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Change the Wi-Fi password in config.h before you use it. The one in the file is public.
- It shows the names of the networks around you, the same names any phone shows. It keeps none of them, except the one you mark as yours.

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
| Phone charger, 5 V | 1 | $0 to $3 | Any old one. The board takes very little. | A USB socket on a power strip or on your router. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone to open the page.

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/air_map/config.h and change AP_PASSWORD to a password of your own, 8 letters or more.
3. Open firmware/air_map/air_map.ino, pick "ESP32 Dev Module" and press Upload.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: look

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It lists channels 1 to 13 with the number of networks on each, and names the quietest of 1, 6 and 11. If it says "Still looking", ask again.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Open its page with a phone

About 5 minutes.

1. Put the board where your router stands, or next to it.
2. On the phone, join the Wi-Fi "AirMap" with your password. The phone may say that this Wi-Fi has no internet. Stay connected.
3. Open the browser and go to http://192.168.4.1

![A small ESP32 board on a short USB cable that runs to a white phone charger. Behind it two home routers with arcs coming out of them. A phone shows a page that says: Move from 6 to 11, with a bar for each channel. The bar for channel 6 is tall and red, the one for 11 is short and green.](images/hero.webp)

**Check:** The page shows thirteen bars and one line of advice, such as "Use channel 11".

The page does not open: switch mobile data off for a moment, so the phone uses the Wi-Fi. Type the address with http:// in front.

### 3. Tell it which network is yours

About 3 minutes.

1. Under "Which one is yours?" choose your own Wi-Fi.
2. Press "Look again" two or three times, a minute apart. The air changes all the time.

**Check:** Your network has the label "yours" in the list. The advice now says to stay or to move, and it says the same most of the time.

Your network is not in the list: it is on 5 GHz only, or its name is hidden. Then read the bars yourself and pick the lowest of 1, 6 and 11.

### 4. Change the channel in your router

About 10 minutes.

1. Open your router's settings page. The address and the password are often on a label under the router.
2. Find the 2.4 GHz wireless settings. Set the channel to the one Air Map names, instead of "Auto". Set the width to 20 MHz.
3. Save. The router's Wi-Fi restarts, and your devices join again by themselves.

**Check:** After a minute, press "Look again". Your network shows the new channel and the advice says to stay.

The router moves back by itself: "Auto" is still on somewhere. Some routers from providers do not let you choose. Ask the provider.

### 5. Look again when the Wi-Fi feels slow

About 2 minutes.

1. Neighbours change their routers. Plug the board in again every few months, or when the Wi-Fi feels slow.
2. Between uses, the board can stay in a drawer.

**Check:** The advice still says to stay.

## How the bars are worked out

A network on your own channel counts 100 percent. One channel away it counts 77, two away 54, three away 31, four away 9, and five or more nothing.

That is multiplied by the signal: 100 for a network at -35 dBm or stronger, 5 for one at -92 or weaker, and a straight line in between.

A bar is the sum over all networks. The advice is the lowest bar among 1, 6 and 11. When two are equal, your own channel wins.

The board says "move" only when the best bar is at least a quarter lower than yours, and lower by 30 points or more.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick air-map. It shows made-up networks in a crowded building.

## Problems

| What you see | What to do |
| --- | --- |
| The advice changes every time you look | Two channels are about equally quiet, so either is fine. The board says "move" only when the gain is clear. |
| All three channels are crowded | Pick the one the board names: it has the weakest neighbours. If your devices can use 5 GHz, move them there and leave 2.4 GHz to the rest. |
| A neighbour sits on channel 3, 4, 8 or 9 | That network disturbs two of the three good channels at once. You cannot fix it. The board counts it. |
| The phone leaves the board's Wi-Fi | Some phones leave a Wi-Fi that has no internet. Choose to stay connected when the phone asks. |
| The page stalls for a few seconds | The board is listening. It has one radio for both jobs. |
| The page says "No answer from the board" | The phone has left the board's Wi-Fi. Join "AirMap" again. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The sums | Passed | 1,931 checks on a computer: how much two channels overlap, how much a strong and a weak network count, empty air, one loud neighbour, a full block of flats, your own network left out, and 500 rounds of random air |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: thirteen bars with the best and the current channel marked, the advice, the list of networks, the choice of your own network, and no sideways scrolling |
| On a real board, compared with what a phone sees | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/air_map/air_map.ino](firmware/air_map/air_map.ino) | The program for the board |
| [firmware/air_map/config.h](firmware/air_map/config.h) | The name and password of its Wi-Fi, and how often it listens |
| [firmware/air_map/channel_logic.h](firmware/air_map/channel_logic.h) | The sums: how crowded a channel is, and which one to pick |
| [firmware/air_map/page.h](firmware/air_map/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page a phone sees |
| [test/test_channels.cpp](test/test_channels.cpp) | 1,931 checks of the sums |
| [test/state.json](test/state.json) | What the pretend board answers |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Wikipedia, List of WLAN channels](https://en.wikipedia.org/wiki/List_of_WLAN_channels): Channels are 5 MHz apart and a network is about 22 MHz wide, so only 1, 6 and 11 do not overlap
- [Espressif, Wi-Fi driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/wifi.html): How the board listens on each channel in turn
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
