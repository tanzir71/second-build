# Site Watch

Tries your web addresses every minute and writes down when one stops answering.

![A small ESP32 board on a short USB cable that runs to a white phone charger. A phone shows a page that says: 1 of 3 is down, with three addresses marked up, down and up. Next to the phone lie three round markers: green, red and green.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

If you run a small shop site, a booking page or a server at home, you want to know that it is down before a customer tells you.

Services that check a site for you exist. The free ones check every five minutes at best, and they can stop being free. A board on your own Wi-Fi checks every minute, costs one board, and keeps the list in your home.

The hard part is not to cry wolf. When your own internet is down, every site looks dead. Site Watch tests its own line first and blames nobody while it is cut off.

## What it does

- Watches up to six web addresses, http or https. Addresses inside your home work too, such as a camera or a printer.
- Tries each one every minute. Two misses in a row count as down.
- Writes down each outage: which address, start, end and length. It keeps the last 200.
- Shows the last answer of each address and how long it took.
- Tests its own internet first. While that is down, nothing is counted against your addresses.
- Adding and removing an address needs a six-digit key that the board shows only over USB.
- Lights its small light while an address is down.

## What it cannot do

- It does not tell your phone. You look at the page or at the light. Sending a message is for a later version.
- It sees your site from your home only. A site can be up for you and down in another country.
- "Up" means the server answered with a number below 400. A page that loads but shows the wrong thing counts as up.
- For https it does not check the certificate. It wants to know that someone answers, not who.
- In a power cut it is off and writes nothing.
- Each try waits up to seven seconds, and the page is slow during a try.
- Anyone on your Wi-Fi can read the list. Only someone with the key can change it. Addresses with a user name and password inside are refused for that reason.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The key is six digits and the page is not encrypted. It stops family and guests from changing the list by mistake. It is not a lock against someone who attacks your Wi-Fi.
- Watch only addresses that are yours or public. One try a minute is gentle, but it is still traffic on someone's server.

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
2. Open firmware/site_watch/site_watch.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set" and shows "key for changes" with six digits. Write the key down. The small light blinks.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Add your first address

About 5 minutes.

1. On a phone on the same Wi-Fi, open the address that status shows.
2. Under "Add an address" type a name, the address with https:// in front, and the key. Press Add.
3. Wait a minute.

![A small ESP32 board on a short USB cable that runs to a white phone charger. A phone shows a page that says: 1 of 3 is down, with three addresses marked up, down and up. Next to the phone lie three round markers: green, red and green.](images/hero.webp)

**Check:** The address shows "up", with "answer 200" and a time in milliseconds.

It shows "no answer": open the same address in the phone's browser and check the spelling. If it shows "answer 403" or "answer 405", the server refuses robots: watch another page of that site.

### 4. Make it fail once

About 5 minutes.

1. Add a second address that does not exist, such as https://example.invalid
2. Wait three minutes and look at the page and at the board.
3. Then press Remove next to it.

**Check:** Before you remove it, it shows "down" with a growing time, and the light on the board is on. Your first address still shows "up".

Both show down: the board has lost its internet. The top of the page says so.

### 5. Put it where it stays

About 2 minutes.

1. Plug the board into a charger anywhere your Wi-Fi reaches, in a small plastic box, so its pins touch nothing. A place where you see its light is best.
2. Save the page to your phone's home screen.

**Check:** A week later the page still answers, and the list of outages is short.

## How a try works

First the board opens a connection to 1.1.1.1 or 8.8.8.8. If neither answers, its own internet is down and this round is skipped.

Then it asks each address for its page and reads the number of the answer. It does not read the page.

200 to 399 is up. Anything else is a miss, and so is no answer within seven seconds.

Two misses in a row start an outage, counted from the first miss. One good answer ends it.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick site-watch. It shows three made-up addresses, one of them down.

## Problems

| What you see | What to do |
| --- | --- |
| Every address is down at once | Then it is your own line, and the page says "The board has no internet". Nothing is written down for that time. |
| It says "answer 301" or "answer 302" | The address has moved and the server points to the new place. That counts as up. Add the new address if you want to watch that one. |
| It says "answer 403", "429" or "503" for a site that works in a browser | The site keeps robots out. Watch a simpler page of it, or its status address if it has one. |
| A short outage is missing | It was shorter than two tries, about two minutes. |
| The page is slow | The board is waiting for an address that does not answer. It waits up to seven seconds for each. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| sitewatch.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The address list and the outage rules | Passed | 43 checks on a computer of what is a good address, a good name and a good answer, and of the list saved and read back. The outage rules are the 296 checks of Net Log |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: three addresses with one down, their answers, the list of outages, and no sideways scrolling |
| On a real board, against a real site | Open | Not done yet |
| A week on a real board | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/site_watch/site_watch.ino](firmware/site_watch/site_watch.ino) | The program for the board |
| [firmware/site_watch/config.h](firmware/site_watch/config.h) | How often it tries, and how long it waits |
| [firmware/site_watch/site_logic.h](firmware/site_watch/site_logic.h) | The list of addresses, and what counts as an answer |
| [firmware/site_watch/down_logic.h](firmware/site_watch/down_logic.h) | The outage rules. The same file as in Net Log |
| [firmware/site_watch/page.h](firmware/site_watch/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page a phone sees |
| [test/test_sites.cpp](test/test_sites.cpp) | 43 checks of the list |
| [test/state.json](test/state.json) | What the pretend board answers |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [MDN, HTTP response status codes](https://developer.mozilla.org/en-US/docs/Web/HTTP/Status): Answers below 400 mean the server is there. 400 and above are errors
- [Cloudflare, 1.1.1.1](https://developers.cloudflare.com/1.1.1.1/): One of the two servers the board uses to test its own internet
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
