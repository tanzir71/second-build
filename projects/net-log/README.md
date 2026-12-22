# Net Log

Writes down every time your internet stops: when, for how long, and whether the Wi-Fi or the line was at fault.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Behind it a home router with one red light. A phone shows a page that says: No internet for 12 min, with a bar for each of the last seven days and a list of outages.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

When the internet is bad, the provider asks: when, and for how long? Without numbers you lose that talk. A list with dates wins it.

A phone cannot keep that list. It sleeps, it leaves the house, and it switches to mobile data without telling you. A board that sits near the router and tries the internet every 30 seconds can.

It also separates two faults that feel the same. Either the Wi-Fi in your home is gone, or the Wi-Fi is fine and the line behind the router is dead. The first is yours to fix. The second is the provider's.

## What it does

- Tries two well-known servers every 30 seconds. One answer is enough.
- Writes down each outage: start, end, length, and whether the Wi-Fi or the line was gone. It keeps the last 200.
- Shows the time without internet for each of the last 7 days, the total and the longest outage.
- Its page opens on any phone or computer on your Wi-Fi. No app and no account.
- Saves the list as a file that a spreadsheet can open. Send that to your provider.
- Leaves out blips shorter than a minute.
- Lights its small light while the internet is down.

## What it cannot do

- It needs power. In a power cut it is off, and so is your router. Those hours are not in the list. Power Log keeps that list.
- Times are right to about 30 seconds.
- It tests one thing: can it reach 1.1.1.1 or 8.8.8.8. A slow line that still answers counts as working.
- While the internet is down you can still read its page, because the page comes from the board. While the Wi-Fi itself is down, you cannot.
- An outage that ends before the board has ever learned the time has to wait for the clock. Eight of them can wait.
- Anyone on your Wi-Fi can read the list. Nobody can change it from the page.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.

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
2. Open firmware/net_log/net_log.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set". The small light on the board blinks slowly.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page. The small light stops blinking.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Open its page

About 2 minutes.

1. On a phone on the same Wi-Fi, open the address that status shows. On many phones http://netlog.local works too.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Behind it a home router with one red light. A phone shows a page that says: No internet for 12 min, with a bar for each of the last seven days and a list of outages.](images/hero.webp)

**Check:** The page says "The internet is working".

The page does not open: the phone is on mobile data or on a guest Wi-Fi. Join the same Wi-Fi as the board.

### 4. Make an outage of your own

About 6 minutes.

1. Pull the cable that brings the internet into your router: the one in the socket marked WAN or Internet. Leave the router switched on.
2. Wait three minutes. The light on the board comes on after about a minute.
3. Open the page. It says "No internet" and counts the minutes.
4. Put the cable back and wait a minute.

**Check:** The list shows one outage of about three minutes, marked "No internet. The Wi-Fi was fine".

Nothing in the list: the cable was out for under a minute. Or your router gets its internet another way, such as a SIM card: switch that off for the test.

### 5. Put it where it stays

About 2 minutes.

1. Plug the board into a charger near the router. Put it in a small plastic box, so its pins touch nothing.
2. Press "Save the list as a file" before you call your provider.

**Check:** After the next real outage, the page shows it.

The list fills with outages marked "The Wi-Fi was gone": the board is too far from the router. Move it closer.

## How an outage is counted

Every 30 seconds the board opens a connection to 1.1.1.1 on port 53. If that fails it tries 8.8.8.8. Both are public and answer day and night.

Two failed tries in a row start an outage. It began at the first of them. One good try ends it.

If the board was off the Wi-Fi at that first try, the outage is marked "The Wi-Fi was gone". Otherwise it is marked "No internet. The Wi-Fi was fine".

The board keeps world time, which it gets from the internet. The page shows it in your phone's own time zone.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick net-log. It shows made-up outages.

## Problems

| What you see | What to do |
| --- | --- |
| The light blinks and never stops | The board has no Wi-Fi name yet, or it has never joined. Send status over USB to see which. |
| It shows outages that you did not notice | Short ones at night are common. If they all say "The Wi-Fi was gone", the board sits too far from the router. |
| An outage is missing | It was shorter than a minute, or the power was off as well. |
| The times are off by hours | The page shows your phone's own time zone. Check the phone's clock. |
| It says the internet works, but pages load slowly | Net Log only asks whether the line answers. It does not measure speed. |
| netlog.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The outage rules | Passed | 296 checks on a computer: one failed try is not an outage and two are, outages that end before the board knows the time, a full list, and a month on a pretend board with random outages |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: a bar for each of seven days, the totals, the list of outages, and no sideways scrolling |
| On a real board, with the router's cable pulled | Open | Not done yet |
| A month next to a real router | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/net_log/net_log.ino](firmware/net_log/net_log.ino) | The program for the board |
| [firmware/net_log/config.h](firmware/net_log/config.h) | How often it tries |
| [firmware/net_log/down_logic.h](firmware/net_log/down_logic.h) | The rules: when a failed try is an outage |
| [firmware/net_log/page.h](firmware/net_log/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page a phone sees |
| [test/test_down.cpp](test/test_down.cpp) | 296 checks of the rules |
| [test/state.json](test/state.json) | What the pretend board answers |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Cloudflare, 1.1.1.1](https://developers.cloudflare.com/1.1.1.1/): One of the two servers the board tries
- [Google Public DNS](https://developers.google.com/speed/public-dns): The other server, 8.8.8.8
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
