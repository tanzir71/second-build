# Push Key

Press the button and a message lands on your phone, or a web address is called. One press, two presses and a long hold each do their own thing.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Its light is green and blue arcs go out from it. A phone next to it shows a message that says: Dinner is ready.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

Sometimes one button is the whole interface you need. "Dinner is ready" to the phones upstairs. "I am at the gate" from an old parent. "Start the pump" to a smart plug. Opening an app for that is slower than shouting.

An ESP32 board has a button and Wi-Fi. This program calls a web address when you press the button. That is the way most services and smart home systems take orders, so the one button can talk to nearly all of them.

## What it does

- One press, two presses and a long hold each call their own web address.
- With a text, it sends the text. That is how a message gets to a phone through ntfy, a free and open notification service that needs no account.
- Without a text, it only calls the address. That is how you trigger a webhook of Home Assistant or a similar system.
- Tries again after 5, 20 and 60 seconds when a message does not get through, then gives up.
- Keeps up to six presses waiting, and sends them in the order you made them.
- The light is on while a message is on its way, and blinks fast when one was given up.
- You set the addresses over the USB cable. The command try sends one at once and shows the answer.

## What it cannot do

- It needs power and Wi-Fi, and for a phone message the internet as well. Do not use it to call for help in an emergency.
- With the public ntfy server, anyone who knows the name of your topic can read your messages and send their own. Make the name long and random, and send nothing private.
- On an https address it does not check who the server is. Someone who controls your network could read or change the message.
- A press is sent 0.4 seconds after you let go, because the board waits to see whether a second press follows.
- The public ntfy server limits how many messages a day one sender may send. It is plenty for a button.
- Three actions per board. More buttons means more boards.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- A web address with a secret in it, such as a webhook, is kept inside the board and is not hidden there. The command status shows it over USB. Clear the three actions before you give the board away: clear 1 to clear 3.
- Think about what the button starts. A press by a child or a cat should do no harm: do not let it open a door or switch on a heater.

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
2. Open firmware/push_key/push_key.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set" and shows three empty lines. The small light on the board blinks slowly.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined". The small light stops blinking.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Get your phone ready

About 5 minutes.

1. On the phone, install the ntfy app from your app store. It is free and needs no account.
2. In the app, subscribe to a topic. Make up a long name that nobody can guess, such as kitchen-7fq2-x9dk-41. Write it down.

**Check:** The app shows your topic, with no messages yet.

You would rather not use a public server: ntfy can run on a computer of your own. Its documentation shows how. Push Key works with any address.

### 4. Tell the board what to send

About 4 minutes.

1. In the Serial Monitor type: set 1 https://ntfy.sh/ and your topic, then a space and your text. For example: set 1 https://ntfy.sh/kitchen-7fq2-x9dk-41 Dinner is ready
2. Type: try 1

**Check:** The board says "The answer was 200. That means yes." and the message arrives on the phone within a few seconds.

"No answer from that address": the Wi-Fi has no internet, or the address has a typing mistake. An answer of 404 or 400 means the address is wrong.

### 5. Press the button

About 2 minutes.

1. Press BOOT once and let go.
2. Set a second action if you like: set 2 for two presses, set 3 for a long hold.
3. Plug the board into a charger where the button is needed, in a small plastic box with the button reachable.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Its light is green and blue arcs go out from it. A phone next to it shows a message that says: Dinner is ready.](images/hero.webp)

**Check:** The light comes on for a second and the phone shows the message.

The board restarts instead: you pressed EN, the other button. BOOT is the one.

## The commands over USB

status shows the Wi-Fi, the three actions and how many messages went out.

set 1 address text saves an action. 1 is one press, 2 is two presses, 3 is a long hold. Leave the text out to only call the address.

try 1 sends an action now and shows the answer. clear 1 empties one.

wifi asks for the name and password of your Wi-Fi. restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Other things one button can do

Any service that gives you a web address to call will work: a smart plug with a local web page, a chat room with an incoming webhook, a spreadsheet script that writes down the time of each press.

Addresses inside your home, such as http://192.168.1.20/on, work with no internet.

## Problems

| What you see | What to do |
| --- | --- |
| The light blinks slowly and never stops | The board has no Wi-Fi name yet, or it has never joined. Send status over USB to see which. |
| The light blinks fast for three seconds | A message was given up after four tries. Send status: "last answer" shows what the other end said. -1 means no answer at all. |
| The message comes late on the phone | Phones hold messages back to save battery. In the phone's settings, let the ntfy app run without battery limits. |
| Two presses send the one-press message twice | The presses were too slow. Press quicker, or raise PRESS_GAP in config.h. |
| It says "Not saved" | The address needs http:// or https:// at the start and no spaces. The text is at most 120 letters, or 40 Bangla letters. |
| A stranger's message appears in your topic | Someone guessed the name. Pick a longer one and set it again on the board and the phone. |
| Home Assistant does not react | Use the address of the webhook as Home Assistant shows it, with http:// and the port. Try it with: try 1 |

## Tests

| Test | Result | How |
| --- | --- | --- |
| What it accepts over USB, and what it does when a message fails | Passed | 61 checks on a computer: good and bad web addresses, texts in Bangla, the tries after 5, 20 and 60 seconds, six presses waiting in order, and the clock running over |
| How the button is read | Passed | 219 checks on a computer: short and long presses, counted presses, a contact that chatters, and the clock running over |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On a real board, a message to a real phone | Open | Not done yet |
| A webhook of a smart home system | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/push_key/push_key.ino](firmware/push_key/push_key.ino) | The program for the board |
| [firmware/push_key/config.h](firmware/push_key/config.h) | How long it waits for an answer and for a second press |
| [firmware/push_key/hook_logic.h](firmware/push_key/hook_logic.h) | The rules: what an action may hold, and when it tries again |
| [firmware/push_key/press_logic.h](firmware/push_key/press_logic.h) | How the button is read |
| [test/test_hook.cpp](test/test_hook.cpp) | 61 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [ntfy, sending messages](https://docs.ntfy.sh/publish/): A message is the body of a web request to the address of a topic
- [ntfy, from your phone](https://docs.ntfy.sh/subscribe/phone/): Subscribing to a topic in the app
- [Home Assistant, automation triggers](https://www.home-assistant.io/docs/automation/trigger/): The webhook trigger: a web address that starts an automation
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
