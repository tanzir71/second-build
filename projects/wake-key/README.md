# Wake Key

Switches your computer on from your phone. One board on your home Wi-Fi sends the wake-up message.

![A small ESP32 board on a USB cable and a phone charger. Green arcs run from it towards a desktop computer whose power light is on. A phone shows a page with three computers, each with a Wake button, and the words: Sent to Desk PC.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour, plus a setting on your computer. Version 0.1. No soldering.

## Why

A desktop computer or a home server uses power all day while it waits for you. Switched off it uses almost none, but then you have to walk to it and press the button.

Most computers can be woken over the network cable. The network socket keeps listening for one special message while everything else is off. This is called Wake on LAN.

Something has to send that message, and it has to be on all the time. A board that takes half a watt is right for that. Wake Key gives it a page with one button for each computer.

## What it does

- Keeps a list of up to eight computers, each with a name.
- Its page has a Wake button for each one. It works from any phone or computer on your Wi-Fi.
- Sends the wake-up message three times, to be sure it arrives.
- Reads addresses the way people write them: with colons, dashes, dots or nothing.
- Adding and removing a computer needs a six-digit key that the board shows only over USB.
- Works with no internet.

## What it cannot do

- The computer has to allow it. "Wake on LAN" has to be on in its set-up screen and in the system. Some laptops and some cheap network cards cannot do it.
- The computer needs a network cable to the router. Waking over Wi-Fi works on very few computers.
- It wakes a computer. It does not switch one off, and it cannot tell whether the computer is on.
- It works inside your home network only. From outside you would need a VPN into your home.
- Anyone on your Wi-Fi can press Wake. Only someone with the key can change the list.
- Many computers do not wake after the power was cut and came back, until you start them once by hand.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The key is six digits and the page is not encrypted. It stops family and guests from changing the list by mistake. It is not a lock against someone who attacks your Wi-Fi.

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

### 1. Switch on Wake on LAN in the computer

About 15 minutes.

1. Restart the computer and open its set-up screen, usually with the Del or F2 key right after you switch it on. Look for "Wake on LAN", "Power on by PCI-E" or "Resume by LAN" and switch it on. Switch "ErP" or "Deep sleep" off if you see it.
2. Windows: open Device Manager, Network adapters, your Ethernet adapter. Under Power Management tick "Allow this device to wake the computer". Under Advanced set "Wake on Magic Packet" to Enabled.
3. Windows: in Control Panel, Power Options, "Choose what the power buttons do", switch "Turn on fast startup" off. With it on, many computers do not wake after a shut-down.
4. Linux: run "sudo ethtool -s eth0 wol g" with the name of your network card. macOS: switch on "Wake for network access" in the energy settings.
5. Write down the hardware address of the network socket. Windows: run "getmac /v" and take the Ethernet line. Linux: "ip link". macOS: Network settings, Ethernet, Details, Hardware.

**Check:** You have an address of 12 letters and digits, such as 3C:52:82:4A:10:9F. With the computer shut down, a small light at its network socket still glows or blinks.

No light at the socket when the computer is off: Wake on LAN is still off in the set-up screen, or this computer cannot do it.

### 2. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/wake_key/wake_key.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set" and shows "key for changes" with six digits. Write the key down. The small light blinks.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 3. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page. The small light stops blinking.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 4. Add your computer and wake it

About 5 minutes.

1. On a phone on the same Wi-Fi, open the address that status shows.
2. Under "Add a computer" type a name, the hardware address and the key. Press Add.
3. Shut the computer down and wait until it is fully off.
4. Press Wake next to its name.

![A small ESP32 board on a USB cable and a phone charger. Green arcs run from it towards a desktop computer whose power light is on. A phone shows a page with three computers, each with a Wake button, and the words: Sent to Desk PC.](images/hero.webp)

**Check:** The page says "Sent to" and the name. The light on the board flashes once. The computer starts within half a minute.

Nothing happens: try again from sleep instead of shut-down. If that works, fast startup or "ErP" is still on. Check the address: it has to be the one of the cable socket, not of the Wi-Fi card.

### 5. Put it where it stays

About 2 minutes.

1. Plug the board into a charger anywhere your Wi-Fi reaches. Put it in a small plastic box, so its pins touch nothing.
2. Save the page to your phone's home screen.

**Check:** The next day the computer still wakes from the phone.

The page is gone the next day: the router gave the board a new number. Use http://wakekey.local, or tell the router to always give the board the same number.

## How the wake-up works

The message is 102 bytes: six bytes of FF, then the computer's hardware address sixteen times. The network socket of a sleeping computer looks for exactly that.

The board sends it to everybody on your network, on port 9. Only the computer with that address reacts.

It is sent three times, 40 milliseconds apart.

The list is kept in the board and survives a power cut.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick wake-key. It shows three made-up computers.

## Problems

| What you see | What to do |
| --- | --- |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| It says "Not sent: the board has no Wi-Fi" | The board lost your Wi-Fi and its light blinks. It tries again every 30 seconds. |
| The computer wakes from sleep, not from shut-down | Windows: switch fast startup off. In the set-up screen, switch ErP or Deep sleep off. |
| The computer wakes by itself at night | Something else on the network wakes it. In Windows, tick "Only allow a magic packet to wake the computer". |
| It does not wake after a power cut | Many computers switch their network socket fully off when the power goes. Start it once by hand. |
| The computer is on Wi-Fi only | Wake Key cannot wake it. Run a network cable to the router. |
| wakekey.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The message and the list | Passed | 76 checks on a computer: the message byte for byte, six ways people write an address and ten ways it goes wrong, the address that reaches everybody on four kinds of network, and the list saved and read back |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: the list of computers, the Wake button and the board's answer, and no sideways scrolling |
| Waking a real computer | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/wake_key/wake_key.ino](firmware/wake_key/wake_key.ino) | The program for the board |
| [firmware/wake_key/config.h](firmware/wake_key/config.h) | How many times the message is sent |
| [firmware/wake_key/wake_logic.h](firmware/wake_key/wake_logic.h) | The message, the addresses and the list |
| [firmware/wake_key/page.h](firmware/wake_key/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page a phone sees |
| [test/test_wake.cpp](test/test_wake.cpp) | 76 checks of the message and the list |
| [test/state.json](test/state.json) | What the pretend board answers |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Wikipedia, Wake-on-LAN](https://en.wikipedia.org/wiki/Wake-on-LAN): The wake-up message: six bytes of FF, then the address sixteen times
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
