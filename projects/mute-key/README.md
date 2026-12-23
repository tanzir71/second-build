# Mute Key

A button on your desk for meetings. One press mutes your microphone, two presses switch the camera, and a hold lets you talk. A Raspberry Pi Pico alone.

![A laptop in a meeting with four people. The tile at the bottom right says: You are muted, and the microphone button is red. A Raspberry Pi Pico on a USB cable lies next to the laptop. A green ring marks its white button.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable is in a drawer. Time: 10 minutes. Version 0.1. No soldering.

## Why

In a meeting you hunt for the microphone button with the mouse while everyone waits. Or you talk for a minute until someone says: you are muted.

A button on the desk is faster. A bought one costs several times as much as a Pico, and often needs its own program on your computer.

A Pico already has a button on it. The computer sees the Pico as a plain keyboard, so nothing is installed. It sends the same shortcut you could type yourself.

## What it does

- Shows up as a keyboard over USB. Windows, Linux and macOS need no driver.
- One press sends one shortcut. Two quick presses send a second one, and a long hold a third.
- A hold can keep its keys down for as long as your finger is on the button. That is how "hold to talk" works in Zoom, Meet and Teams.
- Comes with ready-made sets for Zoom, Google Meet, Microsoft Teams and Discord, on Windows, Linux and Mac. Out of the box it is set for Zoom on Windows.
- Sends media keys too: play or pause, the next song, and sound off for the whole computer.
- Sends F13 to F24, keys that no keyboard has. Use them in a program where you pick the shortcut yourself, and they never clash with anything.
- You set it from a page in Chrome or Edge, with nothing to install. Or you type the commands in any serial terminal.
- The page has a box that shows which keys the computer got, so you can try it with no meeting open.
- Keeps the settings on the board. Plug it into another computer and it works the same.
- Acts as soon as it can. With nothing set for two presses, one press acts the moment you lift your finger.
- Throws a press away if the computer does not take it within a second. A shortcut never arrives late.

## What it cannot do

- Nobody has run it on a real board yet. No computer has seen it as a keyboard.
- It types a shortcut, and that is all. The shortcut goes to the window in front. If your meeting is behind another window, the other window gets it. Zoom can make its shortcuts work from any window, in its keyboard settings.
- It cannot see your meeting, so it does not know if you are muted. The light that "remembers" is a guess. It is wrong as soon as you mute with the mouse.
- Hold to talk has to be switched on in some programs. In Google Meet it is called Push to talk.
- The ready-made sets hold the shortcuts these programs had in December 2026. If a program changes one, change it on the board.
- Letters are sent as places on the keyboard, the way every keyboard does it. On a French or German layout some letters sit elsewhere, and a shortcut with those letters comes out wrong.
- One key at a time, with ctrl, shift, alt and win. It does not type words, and it does not send a row of shortcuts one after another.
- With something set for two presses, one press acts 0.3 seconds after you let go. It has to wait and see if a second press comes.
- The white button is small. It is made for starting the upload mode now and then, not as a key. We do not know how many presses it lasts.
- The white button is also the one that starts upload mode. Hold it while you plug in, and the Pico shows up as a drive. Nothing is lost then.
- A press while the computer sleeps does not wake it. One such press may still arrive as the computer wakes.
- The setup page needs Chrome or Edge on a computer. Firefox and Safari cannot talk to a board over USB.
- The file you drag onto the board was built by us from the code next to it. If you would rather not trust a file, build it yourself. The notes say how.
- For the first Pico (RP2040). Not tried on a Pico W. A Pico 2 has another chip and needs another build.
- The setup page is in English only so far.

## Safety

- Look at the meeting window before you say something that is not for everyone. The button sends a shortcut. It cannot promise that your microphone is off.
- To your computer, a board like this is a keyboard. This one sends only the three shortcuts you set, and only when the button is pressed. Do not plug in a board of this kind from someone you do not know.
- A work computer may not allow a new USB keyboard. Ask before you plug it in there.
- The board has bare metal on both sides. Keep it off metal and away from water.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| Raspberry Pi Pico | 1 | $4 to $7 | The first Pico, with the RP2040 chip. With pins or without: this project uses none of them. | A Pico W, which should work without its light. We have not tried one. |

### From a drawer

You have this already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| Micro USB cable | 1 | $0 to $2 | It has to carry data. Many cables only charge. |  |

Tools: A computer with a USB socket, chrome or Edge, to choose the shortcuts. Or any serial terminal, no program to install.

## Build

### 1. Put the program on the board

About 3 minutes.

1. Open the Files page of this project and download mute_key.uf2.
2. Hold down the white button on the Pico. Keep holding, and plug the cable into your computer. Then let go.
3. A drive named RPI-RP2 shows up, like a USB stick.
4. Drag mute_key.uf2 onto that drive.

![The one thing to buy and the one from a drawer, side by side: a short USB cable, and a Raspberry Pi Pico.](images/exploded.webp)

**Check:** The drive goes away by itself. The light on the Pico stays dark.

No drive shows up: the cable only charges, or the button was not down when the cable went in.

### 2. Try it with no meeting open

About 3 minutes.

1. Press "Open the setup page" below. Use Chrome or Edge on a computer.
2. On that page press "Connect to the board" and pick the board in the list. It shows as "Pico" or as a serial port.
3. Click in the box under "Try it". Then press the white button on the board once.
4. Press it twice, fast. Then hold it down for two seconds.

The page is [setup/index.html](setup/index.html) in this folder. The project's page on the site has a button that opens it.

**Check:** The box says "The computer got: alt + a" for one press and "alt + v" for two. For the hold it says "space", and that it is held down. The light on the Pico flashes each time.

The list is empty: unplug the board and plug it in again, with no button held. The page says this browser cannot talk to a board: use Chrome or Edge on a computer.

### 3. Pick the set for your meeting program

About 2 minutes.

1. On the setup page, under "Ready-made sets", press Use next to the program you meet in.
2. For a program that is not in the list, type its shortcuts under "The three presses" and save them.
3. Close the setup page. The board keeps what you chose.

The page is [setup/index.html](setup/index.html) in this folder. The project's page on the site has a button that opens it.

**Check:** The page says the set is saved on the board, and the three fields show its shortcuts.

A field is not taken: the page says what is wrong with it. "The keys it knows", at the bottom, lists every key.

### 4. Use it in a meeting

About 5 minutes.

1. Start a meeting by yourself, to try it. Click in the meeting window once.
2. Press the white button: the microphone button in the meeting changes. Press again, and it changes back.
3. Press twice, fast: the camera goes off, or on.
4. Mute yourself. Then hold the button and talk. Let go, and you are muted again.
5. In Zoom, open Settings, then Keyboard Shortcuts, and tick the box for a global shortcut next to mute. Then the button works from any window.

![A laptop in a meeting with four people. The tile at the bottom right says: You are muted, and the microphone button is red. A Raspberry Pi Pico on a USB cable lies next to the laptop. A green ring marks its white button.](images/hero.webp)

**Check:** Each press does in the meeting what the same shortcut does when you type it on your keyboard.

Nothing happens: the meeting window is not in front, or the set is for another program. Hold to talk does nothing: in Google Meet, switch on "Push to talk" in the settings first.

## The commands

The Pico is also a serial port, and the setup page talks to it there. You can do the same by hand, in the Serial Monitor of the Arduino IDE or in any terminal program.

status shows the three presses and the light. sets lists the ready-made sets, and use zoom takes one of them.

one alt+a, two alt+v and long hold space set the three presses. long win+l taps its shortcut once, after half a second. two nothing switches a press off.

light flash and light remember set the light. keys lists every key. defaults goes back to how the board came.

Every answer ends with the line ready.

## What a shortcut can be

One key, with ctrl, shift, alt and win in front of it in any mix: ctrl+shift+m. On a Mac, cmd is the key a PC calls win, and option is the one it calls alt. The board takes both names.

The keys: a to z, 0 to 9, f1 to f24, space, enter, esc, tab, backspace, delete, insert, home, end, pageup, pagedown, up, down, left, right, minus, equals, comma, period, slash, printscreen, scrolllock and pause.

Media keys stand alone: mute, volup, voldown, play, next, prev and stop.

ctrl, shift, alt or win alone is a shortcut too. rctrl, rshift, ralt and rwin are the same keys on the right side.

## How it reads the button

The button is looked at 200 times a second. It has to stay one way for 20 thousandths of a second before it counts, so a contact that bounces is one press.

Half a second down is a hold. A second press has to start within 0.3 seconds of the end of the first.

With nothing set for two presses, one press acts as you let go. With nothing set for a hold either, it acts as the button goes down.

A tapped key stays down for 40 thousandths of a second.

## Build it yourself

In the Arduino IDE, add "Arduino Mbed OS RP2040 Boards" in Boards Manager and pick the board "Raspberry Pi Pico". Open firmware/mute_key/mute_key.ino and press Upload. For the first upload, hold the white button while you plug in.

With PlatformIO: platform raspberrypi, board pico, framework arduino.

The file in Files was built with PlatformIO, platform raspberrypi 1.20.0, Arduino Mbed OS core 4.6.0. Its SHA-256 is e25d8b7da06fd54b5a439b6816c15c5a2887e26d8ab7a873022287a39649221d. test/check_uf2.py checks a file block by block, and compares it with your own build.

## Where the settings sit

One block of 4 KB, the fourth from the end of the Pico's flash. Login Key keeps its things in the last three blocks. So one Pico can be a Mute Key today and a Login Key tomorrow, and neither spoils what the other kept.

The settings carry a checksum. After a power cut in the middle of saving, the board starts with the settings it came with.

Raspberry Pi has a file named flash_nuke.uf2. Dragged onto the drive like the program, it erases the whole flash.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Problems

| What you see | What to do |
| --- | --- |
| The drive RPI-RP2 does not show up | Hold the white button down before the cable goes in, and let go after. Try another cable: many only charge. |
| The board is not in the list on the setup page | Unplug it and plug it in again, with no button held. Close other programs that use its port, such as the Serial Monitor of the Arduino IDE. |
| The page says this browser cannot talk to a board | Use Chrome or Edge on a computer. Or set it by hand in a serial terminal. The notes list the commands. |
| The page says the board does not answer as a Mute Key | Another program is on that board. Put mute_key.uf2 on it. |
| A press does nothing in the meeting | Click in the meeting window first. The shortcut goes to the window in front. Check that the set is the one for your program, and for Windows or for a Mac. |
| Something else happens, such as a bookmark window | The shortcut went to another window. In a browser, ctrl+d makes a bookmark. Click in the meeting first. |
| One press is slow | It waits 0.3 seconds to see if a second press comes. Set two presses to nothing, and one press acts at once. |
| Two presses come out as two single presses | Press faster. Or raise SECOND_PRESS_MS in config.h and build the program yourself. |
| A hold starts when you only meant to press | Let go sooner. Half a second down is a hold. |
| Hold to talk does nothing | In Google Meet, switch on "Push to talk" in the settings. In Zoom and Teams it only does something while you are muted. |
| The light says muted, and you are not | The light only counts your presses. Click the microphone button in the meeting once with the mouse, and the two agree again. Or set the light to flash. |
| A letter comes out wrong | Your key layout is not a US or UK one. Find the key that sits where the letter sits on a US keyboard, and write that one. |
| The Pico shows up as a drive again | The white button was down while the cable went in. Unplug it and plug it in again. Your settings are still there. |
| Windows shows a serial port too | That is right. It is the port the setup page talks to. |
| This Pico was a Login Key before. Is that key gone? | Its secret is still in the flash. The two programs keep their things in different places. Put login_key.uf2 back on, and the key works as before. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The rules: shortcuts as text, the settings, the button, and what goes to the computer | Passed | 744 checks on a computer, with a pretend hand and a pretend computer. Among them: 43,006 spellings of shortcuts read back the same; a wrong bit anywhere in the saved settings is noticed; 9,600 presses in 320 runs, with a bouncing button and a busy USB side, are all read right; no key is ever left down; presses made while the computer sleeps are not sent later. We changed two rules on purpose, and the checks failed both times |
| The firmware compiles, and the file to drag is well formed | Passed | For the Raspberry Pi Pico, with version 4.6.0 of the Arduino Mbed OS core. mute_key.uf2 is that build. test/check_uf2.py confirms that it is a UF2 file for the RP2040, that it holds the same bytes as the build, and that it ends 1,948 KB before the block with the settings. We also looked that the button is read from RAM |
| The setup page, with a pretend board | Passed | In a browser, with a pretend board that answers with the recorded words of the real rules (test/talk.txt): connecting, picking a set, saving three presses, a mistake in a field, the light, and the box that shows the keys |
| The shortcuts in the ready-made sets | Passed | Read on 23 December 2026 from the help pages of Google Meet, Microsoft Teams and Discord, and for Zoom from a university's list of its shortcuts |
| On a real Pico: does the computer see a keyboard? | Open | Not done yet |
| The setup page with a real board, in Chrome and in Edge | Open | Not done yet |
| Zoom, Meet, Teams and Discord each take the presses | Open | Not done yet |
| Windows, Linux and macOS each find it with no driver | Open | Not done yet |
| How the white button holds up after a month of meetings | Open | Not done yet |
| A Pico W | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/mute_key.uf2](firmware/mute_key.uf2) | The program, ready to drag onto the board. Built from the three files below |
| [firmware/mute_key/mute_key.ino](firmware/mute_key/mute_key.ino) | The program for the board |
| [firmware/mute_key/config.h](firmware/mute_key/config.h) | The light and the timings of a press |
| [firmware/mute_key/mute_logic.h](firmware/mute_key/mute_logic.h) | The rules: shortcuts as text, the ready-made sets, the settings, the button, and what goes to the computer |
| [setup/index.html](setup/index.html) | The setup page. It talks to the board from Chrome or Edge |
| [test/test_mute.cpp](test/test_mute.cpp) | 744 checks of the rules, with a pretend hand and a pretend computer |
| [test/sim_mute.cpp](test/sim_mute.cpp) | The board's words as a program on a computer |
| [test/talk.txt](test/talk.txt) | A conversation with that program. The setup page was tried against it |
| [test/check_uf2.py](test/check_uf2.py) | Checks the file to drag, block by block |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [Raspberry Pi Pico](https://techshopbd.com/product/raspberry-pi-pico) | Tk 840 | TechShop BD, Bangladesh |

## Sources

- [USB.org, HID Usage Tables](https://usb.org/document-library/hid-usage-tables-15): The number of every key and every media key
- [Google: keyboard shortcuts for Google Meet](https://support.google.com/meet/answer/9298571): Microphone, camera and push to talk in Meet
- [Microsoft: keyboard shortcuts for Microsoft Teams](https://support.microsoft.com/en-us/office/keyboard-shortcuts-for-microsoft-teams-2e8e2a70-e8d8-4a19-949b-4c36dd5292d2): Mute, video and "temporarily unmute" in Teams, on Windows and on a Mac
- [University of Washington: Zoom keyboard shortcuts](https://www.washington.edu/accessibility/meetings/zoom/shortcuts/): Microphone and camera in Zoom, and that Zoom can make a shortcut work from any window
- [Discord: keyboard shortcuts](https://support.discord.com/hc/en-us/articles/225977308-Keyboard-Shortcuts): Mute and deafen in Discord
- [MDN: Web Serial API](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API): How the setup page talks to the board from a browser
- [Raspberry Pi Pico data sheet](https://datasheets.raspberrypi.com/pico/pico-datasheet.pdf): The board, the white button and the drive it shows
- [Raspberry Pi RP2040 data sheet](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf): Reading a button that shares a pin with the flash
- [Mbed OS: FlashIAP](https://os.mbed.com/docs/mbed-os/v6.16/apis/flashiap.html): Writing the settings to flash
- [Arduino core for Mbed OS boards](https://github.com/arduino/ArduinoCore-mbed): The core the program is built on, and its USB keyboard code
- [QMK Firmware](https://qmk.fm/): The idea of a key that does one thing on a tap and another on a hold. No code was taken from it

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
