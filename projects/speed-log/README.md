# Speed Log

Measures your internet speed every half hour, day and night, and shows the hours when it is slow.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Behind it a home router. A phone shows a page that says 4.1 Mbit/s in red, with a bar for each hour of the day. The bars for four hours in the evening are short and red.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

"The internet is slow in the evening" is easy to say and hard to show. The provider asks you to run a speed test, you run one at noon, and it is fine.

One test says nothing about a day. A row of tests does: every half hour, also at night, also when nobody is at home. After a few days you see which hours are slow, and by how much.

Programs for this exist, but they need a computer that is always on. This is one small board in a charger. Net Log, its sister, writes down when the internet is gone. Speed Log writes down when it is there but slow.

## What it does

- Downloads up to one megabyte of a test file every 30 minutes, on four connections at once, and writes down how fast it came.
- Keeps the last 336 tests. That is one week. They are still there after a power cut.
- Knows what is usual for your line: the middle speed of the last week. A test below half of that is called slow.
- Shows every test of the last 24 hours, and the middle speed for each hour of the day over the last week. Slow ones are red.
- Lists the slow tests and the failed ones, with the reason: no Wi-Fi, no answer, or it stopped in the middle.
- Its page opens on any phone or computer on your Wi-Fi. No app and no account.
- Saves every test as a file that a spreadsheet can open. Send that to your provider.
- Tells you when a number is the board's own limit and not your line.

## What it cannot do

- It cannot measure a fast line in full. The maker of the chip gives 20 Mbit/s for downloads over the air, and this program will often reach less. If you pay for 50, it cannot show you 50. It can show you that the evening is much slower than the morning.
- The further away the test server is, the lower the board's limit. The page shows the limit and says "or more" when a test comes close to it.
- It measures the download only, not the upload.
- It measures over Wi-Fi. A bad Wi-Fi spot looks like a slow line. Put the board close to the router.
- It uses data: up to 48 MB a day, about 1.5 GB a month. If you pay for each gigabyte, test less often.
- If somebody at home is watching a film during a test, the test gets what is left. One slow test means little. The same hour slow on five days means something.
- The page does not answer while a test runs, for up to ten seconds.
- The test file comes from Cloudflare, a company we have nothing to do with. If they change it, you set another address in config.h.
- Anyone on your Wi-Fi can read the list. Nobody can change it from the page.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The test server sees the internet address of your home, like every website you open. The board sends it nothing else.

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
2. Open firmware/speed_log/speed_log.ino, pick "ESP32 Dev Module" and press Upload.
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

### 3. Run the first test

About 3 minutes.

1. In the Serial Monitor type: test
2. Wait up to ten seconds. The light on the board is on while it tests.

**Check:** It says "Test:" and a speed in Mbit/s, and how fast the server answered.

It says "Test failed: the test server did not answer": open any website on your phone, on the same Wi-Fi. If that works, your network blocks the test server. Set another one in config.h. The guide says how.

### 4. Open its page

About 2 minutes.

1. On a phone on the same Wi-Fi, open the address that status shows. On many phones http://speedlog.local works too.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Behind it a home router. A phone shows a page that says 4.1 Mbit/s in red, with a bar for each hour of the day. The bars for four hours in the evening are short and red.](images/hero.webp)

**Check:** The page shows the speed of the test you just ran.

The page does not open: the phone is on mobile data or on a guest Wi-Fi. Join the same Wi-Fi as the board.

### 5. Put it where it stays

About 5 minutes.

1. Plug the board into a charger in the same room as the router. Put it in a small plastic box, so its pins touch nothing.
2. Leave it for a day. After four hours it knows what is usual. After a day the picture "By hour of the day" is full, and after a week you can trust it.
3. Press "Save every test as a file" before you call your provider.

**Check:** After a day the page shows 48 tests in the last 24 hours.

There are far fewer than 48: the board loses the Wi-Fi or its power. The list of failed tests says which times. Move it closer to the router.

## How a test works

The board opens four connections to the test server and asks for 250,000 bytes on each. The time starts when the last of the four begins to deliver, and stops when the first is done. So it only counts the time in which all four are busy.

A test never takes more than ten seconds. On a slow line it stops with less than a megabyte. If nothing comes for four seconds, the test counts as failed.

The speed is in Mbit/s, millions of bits a second. That is the number in your contract. Eight bits are one byte, so 8 Mbit/s is one megabyte a second.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## What the board cannot measure

The board takes in 5,760 bytes on one connection. Then the server has to wait until the board says it got them. That trip there and back takes time, and in that time nothing comes.

So the most it can measure is: connections, times 5,760 bytes, divided by the time of one trip. With four connections and a server 10 milliseconds away that is 18 Mbit/s. With a server 60 milliseconds away it is 3.

The board measures the trip in every test. When a test comes within a fifth of that limit, the page says "or more".

## Another test server

In config.h, TEST_HOST is the name of the server and TEST_PATH is the file on it. If the path ends with an equals sign, the board adds the number of bytes it wants. If not, it asks for the first part of the file.

The file has to be larger than TEST_BYTES and has to come over http. Pick a server near you, and one that offers its files for tests. Some providers have one: ask yours.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick speed-log. It shows a made-up week with a few slow hours every day.

## Problems

| What you see | What to do |
| --- | --- |
| The speed is much lower than on your phone | That is expected on a fast line. The board has a small radio and little memory. Compare the board with itself: the evening with the morning. |
| It says "or more" behind the speed | The test came close to what the board can measure to that server. Your line is that fast, or faster. In config.h, CONNECTIONS 6 moves the limit up a little. |
| Every test is slow, day and night | The board is too far from the router. Move it to the same room for a day and compare. |
| It never says "slow", although the internet feels slow | Slow means below half of the usual. If your line is slow all week, that is the usual. Or the slow part is still faster than the board can measure. |
| Tests fail with "The test server sent no file" | Something answers in the server's place, often a login page of the Wi-Fi, or the address in config.h is a wrong one. The address has to work with http, without the s. |
| Tests fail with "It stopped in the middle" | The line went dead during the test, or it was too slow to measure anything. If it happens at the same hour every day, write it down for your provider. |
| It uses too much data | In config.h set TEST_EVERY_MINUTES to 60, or TEST_BYTES to 500000. Either one halves it. |
| The light blinks and never stops | The board has no Wi-Fi name yet, or it has never joined. Send status over USB to see which. |
| The times are off by hours | The page shows your phone's own time zone. Check the phone's clock. |
| speedlog.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | A test may be running: wait ten seconds. If it stays, the phone and the board are not on the same Wi-Fi, or the board has no power. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The rules: how speed is measured, and what is called slow | Passed | 312 checks on a computer. A pretend network delivers files at known speeds, from 64 kbit/s to 40 Mbit/s, and 600 lines picked at random. The measured speed was within 2 % of the true one, give or take one look of the board. Also: a line that dies in the middle, a wrong answer from the server, a full list, a power cut, and the clock running over. Five rules were broken on purpose, and the checks noticed each time |
| The same test against the real server, from a computer | Passed | test/try_speed.cpp sends the board's request and reads the answer with the board's rules. On 23 December 2026 it measured 22 to 25 Mbit/s with four connections |
| The limit that the page shows | Passed | From a computer that takes in as little at a time as the board does, to a server 180 ms away: 0.23, 0.92 and 1.35 Mbit/s with one, four and six connections. The rule says 0.25, 1.0 and 1.5. On a computer only. A real board also has its radio to slow it down |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: a normal test, a slow one, one at the limit, two kinds of failed ones, the first day, no tests at all, no clock, a board that does not answer, the saved file, and no sideways scrolling |
| On a real board: how fast it can measure at the most | Open | Not done yet |
| A week next to a real router, compared with a computer on a cable | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/speed_log/speed_log.ino](firmware/speed_log/speed_log.ino) | The program for the board |
| [firmware/speed_log/config.h](firmware/speed_log/config.h) | How often it tests, how much it downloads, and from where |
| [firmware/speed_log/speed_logic.h](firmware/speed_log/speed_logic.h) | The rules: how the speed is measured, and what is slow |
| [firmware/speed_log/page.h](firmware/speed_log/page.h) | The page, packed for the board |
| [page/index.html](page/index.html) | The page itself |
| [test/test_speed.cpp](test/test_speed.cpp) | 312 checks of the rules |
| [test/try_speed.cpp](test/try_speed.cpp) | The same test from a computer, against the real server |
| [test/make_state.cpp](test/make_state.cpp) | Makes the made-up week for the pretend board |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Cloudflare, the speed test module](https://github.com/cloudflare/speedtest): The address of the test file. Cloudflare's own speed test page uses the same one
- [Espressif, ESP32 Wi-Fi throughput](https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-guides/wifi.html): What the maker of the chip measured: 20 Mbit/s for a download over the air
- [RFC 7323, TCP Extensions for High Performance](https://www.rfc-editor.org/rfc/rfc7323): Why a small intake and a far server make a slow connection
- [Alex Justesen, Speedtest Tracker](https://github.com/alexjustesen/speedtest-tracker): The best known program that does this on a computer. We took the idea, not the code
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
