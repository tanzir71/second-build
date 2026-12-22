# Power Log

Writes down every power cut: when the power went and for how long. One board on a phone charger.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Next to it a phone shows a page that says: The power is on, with a bar for each of the last seven days and a list of power cuts.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

Where the power goes often, you want numbers. How many hours a day? At what time? They tell you when to pump water or charge a phone, and whether a battery or a solar panel is worth its price.

A board on a phone charger cannot see the power go, because it goes dark too. But it can save the time once a minute. When it starts again, the gap between the last saved time and now is the power cut.

The hard part is the clock: the board has none that lives through a cut. Power Log takes the time from the internet when your home Wi-Fi is back, or from your phone when you open its page. The software is the project. The hardware is one board that any electronics shop sells.

## What it does

- Writes down each power cut: start, end and length. It keeps the last 200.
- Shows the hours without power for each of the last 7 days, and the totals for 7 and 30 days.
- Makes its own Wi-Fi. You join it with a phone and open a page. No app, no account, no internet.
- On your home Wi-Fi it sets its clock by itself after each cut.
- Saves the list as a file that a spreadsheet can open.
- Leaves out restarts and flickers shorter than two minutes.

## What it cannot do

- Times are right to about a minute, because the board saves the time once a minute.
- After a cut it needs the time from somewhere: your home Wi-Fi, or a phone that opens its page. It works the cut out at that moment, however late that is.
- If the power went several times before the board got the time, it writes one long entry, with a note of how long the power was on in between.
- It watches the socket it is plugged into. A pulled plug or a tripped breaker looks the same as a power cut.
- It is a notebook, not an alarm. It does not tell you when the power goes.
- Anyone who knows its Wi-Fi password can read the list. While the board has no clock, they can also set it.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Change the Wi-Fi password in config.h before you use it. The one in the file is public.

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
| Phone charger, 5 V | 1 | $0 to $3 | Any old one. The board takes very little. | A USB socket on a power strip. It has to lose power when the mains goes. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone to read the list.

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/power_log/config.h and change AP_PASSWORD to a password of your own, 8 letters or more.
3. Open firmware/power_log/power_log.ino, pick "ESP32 Dev Module" and press Upload.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It answers with "clock: none" and "power cuts written down: 0". The small light on the board blinks slowly.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Open its page with a phone

About 5 minutes.

1. On the phone, open the Wi-Fi settings and join "PowerLog" with your password. The phone may say that this Wi-Fi has no internet. Stay connected.
2. Open the browser and go to http://192.168.4.1
3. The page gives the board the time from your phone. You do nothing for that.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Next to it a phone shows a page that says: The power is on, with a bar for each of the last seven days and a list of power cuts.](images/hero.webp)

**Check:** The page says "The power is on" and, at the bottom, "The board got the time from a phone." The light on the board stops blinking.

The page does not open: switch mobile data off for a moment, so the phone uses the Wi-Fi. Type the address with http:// in front.

### 3. Give it your home Wi-Fi, if you have one

About 5 minutes.

1. With home Wi-Fi the board fetches the time by itself after every cut, as soon as your router is back. Without it, skip this step.
2. In the Serial Monitor type: wifi
3. Type the name of your Wi-Fi, then its password. The board starts again.
4. Type: status

**Check:** It says "home Wi-Fi: joined" and "clock: internet". A phone on your home Wi-Fi opens the page at the address that status shows.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 4. Make a power cut of your own

About 5 minutes.

1. Plug the board into a phone charger in the wall. Open the page once, so the board knows the time. Then wait two minutes.
2. Pull the charger out of the wall. Wait five minutes. Put it back.
3. Without home Wi-Fi: join "PowerLog" again and open the page.

**Check:** The list shows one cut of about five minutes, at the right time of day.

No cut in the list: it was off for less than two minutes, which counts as a flicker. Or the board got its power from a laptop or a power bank that never went off.

### 5. Put it where it stays

About 2 minutes.

1. Choose a socket that is always on and away from water. Put the board in a small plastic box, or tape it to the cable, so its pins touch nothing.
2. Without home Wi-Fi, open the page once after a power cut. The light blinks while the board waits for the time.
3. Press "Save the list as a file" now and then. The board keeps the last 200 cuts.

**Check:** After the first real power cut, the page shows it.

A cut is wrong by hours: the phone that gave the time had a wrong clock. Type clear in the Serial Monitor to empty the list.

## How a cut is worked out

Once a minute the board saves the time. When it starts, it waits until it gets the time again. The cut runs from the last saved time to the moment the board started.

A gap under two minutes counts as a restart.

If earlier starts never got the time, the board has counted how long they ran. That time is taken off the cut, and the entry gets a note.

The board keeps world time. The page shows it in your phone's own time zone.

Saving once a minute erases each spot of the memory about 1,000 times a year. The memory is made for 100,000.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node test/mock_board.mjs

Then open http://localhost:8046. It shows made-up power cuts, and answers like the real board.

## Problems

| What you see | What to do |
| --- | --- |
| The page says "No answer from the board" | The phone has left the board's Wi-Fi. Join "PowerLog" again. Some phones leave a Wi-Fi with no internet by themselves: choose to stay connected when the phone asks. |
| The light keeps blinking | The board has no clock. Open its page once, or give it your home Wi-Fi with the wifi command. |
| A short cut is missing | Cuts under two minutes are left out. The board cannot tell them from a restart. |
| An entry says the power came back in between | The power went more than once before the board got the time. It knows how long it ran in between, but not when. With home Wi-Fi this happens less. |
| Every cut starts up to a minute early | The board saves the time once a minute, so a cut starts at the last saved minute. A smaller SAVE_EVERY in config.h makes the steps finer and wears the memory faster. |
| It shows cuts that did not happen | Someone pulled the plug, or the charger sits loose in the socket. Power Log sees its own socket only. |
| powerlog.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The sums | Passed | 6,201 checks on a computer: a week on a pretend board, flickers, starts with no clock, a phone with a wrong clock, a full list, and 2,000 power cuts of random length |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| The page, against a pretend board | Passed | In a browser at phone width: a bar for each of seven days, the totals, a cut that runs across midnight split over two days, and the page gave the pretend board the time when it had none |
| On a real board, with a real power cut | Open | Not done yet |
| A month in a socket | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/power_log/power_log.ino](firmware/power_log/power_log.ino) | The program for the board |
| [firmware/power_log/config.h](firmware/power_log/config.h) | Wi-Fi name and password, and how often it saves |
| [firmware/power_log/cut_logic.h](firmware/power_log/cut_logic.h) | The sums: when a gap is a power cut |
| [firmware/power_log/page.h](firmware/power_log/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page a phone sees |
| [test/test_cuts.cpp](test/test_cuts.cpp) | 6,201 checks of the sums |
| [test/mock_board.mjs](test/mock_board.mjs) | A pretend board, to try the page on a computer |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Espressif, Non-volatile storage library](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/storage/nvs_flash.html): How the board's memory spreads its writes: 126 entries to a page, and a page is erased only when it is full
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut
- [seemoo-lab/openhaystack](https://github.com/seemoo-lab/openhaystack): The idea behind this project: a board that anyone can buy, and software that gives it a job. No code was copied

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
