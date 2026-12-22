# Clip Box

Carries a link or a note from your phone to your computer and back. Paste it on one, copy it on the other. No account and no cloud.

![An open laptop whose screen shows a page called Clip Box with a web address and a Copy button. In front of it a phone shows the same page. To the left a small ESP32 board on a short USB cable to a white phone charger, with blue arcs towards the phone and the laptop.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

You have a link on the phone and need it on the computer. Or an address on the computer that the phone should call. People mail it to themselves, or send it to a friend and say sorry.

The phones and computers of one maker can share a clipboard. Mix two makers and it stops. A web page works on all of them. This board serves one page, and everything pasted into it shows on every device in your home that opens it.

## What it does

- One page with a box to type or paste into, and a list of the last six texts.
- A text put in on one device shows on all the others within four seconds.
- Each text has a Copy button. A web address also has an Open link.
- Takes texts of up to 2,000 bytes, in any language. Line breaks stay as they are.
- Keeps the texts in memory only. Unplug the board and they are gone. A text is also thrown away after 24 hours.
- Works with no internet. The texts never leave your home.
- The same text put in twice is kept once, and moves to the top.

## What it cannot do

- Everyone on your Wi-Fi can read the box and change it. There is no password on the page. Do not put passwords or bank details in it.
- The page is not encrypted. That matters little on a home Wi-Fi with a password, and a lot on a shared one.
- Text only. No pictures and no files.
- Six texts. The seventh pushes the oldest out.
- It works at home only, where the board and the device are on the same Wi-Fi.
- On a few old browsers the Copy button cannot copy. Then select the text by hand.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Do not put passwords, card numbers or one-time codes for a bank in it. Anyone on the Wi-Fi can read the box, guests included.
- Do not use it on the Wi-Fi of an office, a hostel or a café. Everyone there could read the box.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name. The texts need no clearing: they are gone when the power goes.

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
2. Open firmware/clip_box/clip_box.ino, pick "ESP32 Dev Module" and press Upload.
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

### 3. Open the page on two devices

About 3 minutes.

1. On a phone on the same Wi-Fi, open the address that status shows. On many devices http://clipbox.local works too.
2. Open the same address on a computer.
3. Save the page as a bookmark on both, or put it on the phone's home screen.

**Check:** Both show "Nothing yet." under "In the box".

The page does not open: the device is on mobile data or on a guest Wi-Fi. Join the same Wi-Fi as the board.

### 4. Send a text across

About 2 minutes.

1. On the phone, paste a web address into the box and press "Put it in the box".
2. Look at the computer. Press Copy there, then paste somewhere.

![An open laptop whose screen shows a page called Clip Box with a web address and a Copy button. In front of it a phone shows the same page. To the left a small ESP32 board on a short USB cable to a white phone charger, with blue arcs towards the phone and the laptop.](images/hero.webp)

**Check:** The address shows on the computer within four seconds, and what you paste is the same address, letter for letter.

Copy says "Select it by hand": this browser does not let the page copy. Mark the text and copy it yourself.

### 5. Put it where it stays

About 1 minutes.

1. Plug the board into a charger anywhere in reach of your Wi-Fi, in a small plastic box so that its pins touch nothing.

**Check:** The page still opens from both devices.

The light blinks: the board is too far from the router.

## Why a text cannot harm the page

Someone could paste a piece of a web page into the box, with a script in it. The board treats every text as letters and nothing else.

On its way out, the signs < > and & are written as numbers. On the page, a text is placed as text, never as HTML. The check with made-up texts includes one that tries this.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick clip-box. It shows four made-up texts.

## Problems

| What you see | What to do |
| --- | --- |
| The light blinks and never stops | The board has no Wi-Fi name yet, or it has never joined. Send status over USB to see which. |
| The box is empty in the morning | Texts are thrown away after 24 hours, and all of them in a power cut. Change FORGET_AFTER_HOURS in config.h. 0 keeps them until the power goes. |
| A long text is cut off | One text holds 2,000 bytes: about a page of English, or 650 Bangla letters. Split it in two. |
| Question marks in a text | The text held bytes that are not proper letters, often from a broken copy. Copy it again from where it came. |
| A guest could read the box | Yes, anyone on the Wi-Fi can. Put guests on the router's guest Wi-Fi: most routers keep that apart from your own devices. |
| clipbox.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| What the box keeps and how it is written out | Passed | 38 checks on a computer: Bangla and smileys, broken letters, texts that are too long, 20,000 texts of random bytes that all come out as proper text, 5,000 texts that come back from the page exactly as they went in, and HTML that stays text |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: four texts, one of them Bangla and one with HTML in it that shows as plain text, an Open link on the web address, and no sideways scrolling |
| On a real board, between a phone and a computer | Open | Not done yet |
| The Copy button on an iPhone and on an old Android phone | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/clip_box/clip_box.ino](firmware/clip_box/clip_box.ino) | The program for the board |
| [firmware/clip_box/config.h](firmware/clip_box/config.h) | After how many hours a text is thrown away |
| [firmware/clip_box/clip_logic.h](firmware/clip_box/clip_logic.h) | The rules: what a text may hold and how it is written out |
| [firmware/clip_box/page.h](firmware/clip_box/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page every device sees |
| [test/test_clip.cpp](test/test_clip.cpp) | 38 checks of the rules |
| [test/state.json](test/state.json) | What the pretend board answers |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [MDN, Clipboard API](https://developer.mozilla.org/en-US/docs/Web/API/Clipboard_API): Why a page without https needs the older way to copy
- [RFC 3629, UTF-8](https://www.rfc-editor.org/rfc/rfc3629): What counts as a proper letter, so that a long text is cut between two letters
- [RFC 8259, JSON](https://www.rfc-editor.org/rfc/rfc8259): How a text is written out so that the page reads it back exactly
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
