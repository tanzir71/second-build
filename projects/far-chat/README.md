# Far Chat

Short text messages between two or more boards, with no internet, no SIM card and no router. Each board makes a small Wi-Fi for the phone next to it, and passes on what it hears.

![Two ESP32 boards, far apart, each on a cable to a white power bank. Green arcs run from one board towards the other. Next to each board lies a phone with a page called Far Chat: it says "1 other board in reach" and shows three messages in bubbles, the last one "No. It is going down now."](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $8 to $14 for two boards. Cables and chargers are in a drawer. Every board more adds reach. Time: 45 minutes. Version 0.1. No soldering.

## Why

When the mobile network is down, or there is none, the phones in two houses cannot reach each other, even when the houses are a short walk apart.

Two of the cheapest boards can. They talk to each other directly by radio. Your phone joins the small Wi-Fi of the board next to you and opens a page. No app, no account, no SIM card.

A third board, anywhere between the two, passes messages on. It needs only power. A row of boards reaches as far as the row is long.

## What it does

- Sends text messages of up to 200 bytes: 200 English letters, or about 66 Bangla letters.
- Every board that hears a message passes it on once, up to four boards in a row. You can set that from 0 to 8.
- Locks every message with a group word that you choose. A board with another word shows nothing and passes nothing on.
- Shows under your message how many boards passed it on, and under a message you got how many boards it came through.
- Shows how many other boards are in reach right now.
- Several phones can use one board. Each person types a name.
- Keeps the newest 40 messages, for a phone that joins later.
- Also works from the Serial Monitor of a computer, with no phone.

## What it cannot do

- We have not measured how far it reaches. It is the same radio as Wi-Fi: think of a few rooms indoors, and more in open air. It is not the kilometres of a LoRa radio.
- Nothing tells you that a message arrived. "Passed on by 1 board" means that one board near you repeated it, no more.
- A board that is off or out of reach when you send misses the message for good. Nothing is kept for later and sent again.
- Messages live in the board's memory only. A power cut or a restart empties the list.
- While your phone is on the board's Wi-Fi it has no internet. Some phones leave such a Wi-Fi by themselves.
- Up to four phones on one board at a time.
- Everyone who has the group word reads everything, and can write under any name.
- The lock was written for this project and checked on a computer against another program. Nobody has reviewed it.
- A board that has just started again can show a message a second time, if somebody recorded it from the air and plays it back.
- Nobody has run it on a real board yet.
- The page is in English only so far.

## Safety

- Do not count on it when a life depends on the message. Radio fails, and nothing here tells you that a message did not arrive.
- Give your boards their own group word before you write anything private. The word in the program is public: every copy of this project has it.
- The lock hides the text and the names. It does not hide that boards are talking, when, how much, or which board sent a packet.
- The group word is kept inside the board, and it is not hidden there. Someone who takes a board can read it out. Then give the other boards a new word.
- If you erase a board completely and put the program on again, give the whole group a new word. The board counts its starts so that no message number is used twice, and erasing sets that count back.
- Change the Wi-Fi password in config.h before you use it. The one in the file is public.
- Anyone who has the Wi-Fi password of a board can read its list and send as anyone.
- It sends on a Wi-Fi channel, at the power every Wi-Fi device uses. Check the rules for 2.4 GHz radio where you live before you put boards outdoors.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit boards, 30 pins | 2 or more, one for each place | $8 to $14 | The cheapest ESP32 board with a USB socket. Pins fitted or not: this project uses none of them. | Any other boards with the plain ESP32 chip, such as the 38 pin one. They can be mixed. |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 for each board | $0 to $4 | Most of these boards take micro USB. One cable has to carry data, to put the program on. Many cables only charge. |  |
| Phone charger, 5 V | 1 for each board | $0 to $6 | Any old one. The board takes very little. | A power bank, so it works in a power cut. Some power banks switch off when this little power is used. |

Tools: A computer with the Arduino IDE, once, to put the program on the boards, a phone for each place.

## Build

### 1. Put the program on both boards

About 25 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/far_chat/config.h and change AP_PASSWORD to a password of your own, 8 letters or more.
3. Open firmware/far_chat/far_chat.ino, pick "ESP32 Dev Module" and press Upload.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: status
5. Do the same with the second board. It is the same program for every board.

![The things to buy, side by side: two ESP32 boards.](images/exploded.webp)

**Check:** It answers with the name of its own Wi-Fi, such as "FarChat-3A7F", and says the group word is the PUBLIC one.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give them a group word

About 5 minutes.

1. Think of a long word or a short sentence that nobody will guess. 8 to 60 letters.
2. With the first board on the computer, type in the Serial Monitor: group and then your word. For example: group mango tree behind the blue gate
3. The board starts again. Type: status
4. Do the same with every other board, with the very same word. Capital letters and spaces count.

**Check:** Status says "group word: your own" on every board.

"Not saved": the word is shorter than 8 letters or longer than 60.

### 3. Open the page

About 5 minutes.

1. Give both boards power, a few steps apart.
2. On a phone, open the Wi-Fi settings and join the Wi-Fi whose name starts with FarChat, with your password. The phone may say that this Wi-Fi has no internet. Stay connected.
3. Open the browser and go to http://192.168.4.1
4. Wait half a minute.

![Two ESP32 boards, far apart, each on a cable to a white power bank. Green arcs run from one board towards the other. Next to each board lies a phone with a page called Far Chat: it says "1 other board in reach" and shows three messages in bubbles, the last one "No. It is going down now."](images/hero.webp)

**Check:** The page says "1 other board in reach."

The page does not open: switch mobile data off for a moment, so the phone uses the Wi-Fi. Type the address with http:// in front. It stays at "No other board in reach": the two boards do not have the same group word.

### 4. Send the first message

About 5 minutes.

1. Join a second phone to the other board, the same way. With only one phone: leave the other board on the computer and read along in the Serial Monitor.
2. On the first phone type your name and a message, and tap Send.

**Check:** The message appears on the other phone within a few seconds, or in the Serial Monitor at once. Under your own message it says "passed on by 1 board".

Nothing arrives: type status on the other board. "of them not ours or damaged" counting up means the group words differ.

### 5. Put them where they stay

About 5 minutes.

1. Put one board in each place, near a window that faces the other place, as high as you can.
2. Send a message each way.
3. If nothing arrives, put a third board on power somewhere between the two. It needs no phone.

**Check:** Both pages say that a board is in reach, and messages arrive both ways.

It works in one room and not between the houses: the way is too long or there is too much wall. Every board in between helps.

## How the lock works

The group word is turned into a key by hashing it 20,000 times with SHA-256. That makes guessing words slow. A long word is still the better protection.

Every message is locked with ChaCha20-Poly1305, as RFC 8439 describes it. The sender's address and a number that goes up are part of the lock, so no two messages are locked the same way.

A board takes each number from a sender only once, and keeps track of the last 64. That is what stops a recorded message from being shown again.

The hop count is the one thing outside the lock, because every board has to lower it. A stranger can change it, up to 8. The board shows a message once, however it arrived.

The code is in chat_logic.h and fits on a few screens. test/make_vectors.py makes the answers it is checked against.

## More reach

Height and a clear view help most. A board at a window does better than one behind two walls.

Every board between two places adds a step. HOPS in config.h sets how many steps a message may take.

LONG_RANGE 1 in config.h makes the boards talk to each other in a slower mode of this chip that is made for distance. Every board needs the same setting. We have not tried it.

## The commands over USB

status shows the Wi-Fi name, whether the group word is your own, the boards in reach and the counts.

say and a text sends a message under the name USB. list shows the messages.

group and a word sets the group word. group alone goes back to the public word. restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick far-chat. It shows five messages between two houses.

## Problems

| What you see | What to do |
| --- | --- |
| The page does not open | The phone left the board's Wi-Fi, or uses mobile data. Join the FarChat Wi-Fi again and switch mobile data off for a moment. The address is http://192.168.4.1 |
| "No other board in reach right now" | The boards say hello every 20 seconds, so wait half a minute first. Then check the group word on both, and that RADIO_CHANNEL in config.h is the same. |
| A red line says the board still uses the public group word | Type group and your own word over USB, on every board. |
| Under your message: "no board has passed it on yet" | No board in reach repeated it. The other board is off, too far, or has another group word. With HOPS set to 0 nothing is ever passed on. |
| "Too many messages are waiting to go out" | Wait two seconds and send again. The board sends every message twice and keeps room for six at a time. |
| "That name is too long" | A name holds 15 bytes. A Bangla letter takes three. |
| A message shows twice after a board started again | The board forgot what it had seen. Somebody near you repeated an old packet. It cannot be read or changed without the group word. |
| The list is empty after a power cut | Messages are kept in memory only. That is on purpose: nothing readable stays in a board that someone takes. |
| It says the board has used up its message numbers | That takes 65,535 starts. Put the program on again with "Erase All Flash" switched on in the Tools menu, and give the group a new word. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The lock, against another program | Passed | 79 messages, of every length from 0 to 69 bytes and nine longer ones up to 256, come out byte for byte as Python's cryptography package makes them, open again, and are refused when one bit is changed. The key of four group words, one in Bangla, matches the same steps done in Python |
| The packet and the passing on | Passed | 537 checks on a computer in all: every one of the bits of a packet is covered but the hop count, a street of eight boards passes a message exactly as far as its hops allow and no board passes it twice, twelve boards that all hear each other send 13 packets and then fall silent, a board of another group shows and passes on nothing, a recorded packet is refused 50 times, and 200,000 damaged packets get nothing in |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: five messages, one in Bangla, with who sent them and how far they came. No name and no text are said, a text of 201 bytes cannot be sent, text that names a web tag is shown as plain letters, and the public group word gives a red line |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On two real boards, in one room | Open | Not done yet |
| How far it reaches, indoors and in open air | Open | Not done yet |
| Three boards in a row, the middle one only passing on | Open | Not done yet |
| The long range mode of the chip | Open | Not done yet |
| A review of the lock by someone who knows cryptography | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/far_chat/far_chat.ino](firmware/far_chat/far_chat.ino) | The program for every board |
| [firmware/far_chat/config.h](firmware/far_chat/config.h) | The Wi-Fi name and password, the public group word, the channel and the hops |
| [firmware/far_chat/chat_logic.h](firmware/far_chat/chat_logic.h) | The rules: the lock, the packet, and what a board does with a packet it hears |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_chat.cpp](test/test_chat.cpp) | 537 checks of the rules |
| [test/make_vectors.py](test/make_vectors.py) | Makes the answers from Python that the lock is checked against |
| [test/vectors.h](test/vectors.h) | Those answers |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Meshtastic](https://meshtastic.org/docs/overview/): The idea: text over cheap radios, passed on from board to board. No code was taken from it. It reaches much further, with LoRa radios
- [ESP-IDF, ESP-NOW](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/network/esp_now.html): Boards that talk directly: 250 bytes at most in one message, and sending to all
- [RFC 8439, ChaCha20 and Poly1305](https://www.rfc-editor.org/rfc/rfc8439): The lock on every message
- [Python cryptography, authenticated encryption](https://cryptography.io/en/latest/hazmat/primitives/aead/): The other program our lock was checked against
- [ESP-IDF, Wi-Fi](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/network/esp_wifi.html): A board that is a Wi-Fi of its own, and the long range mode
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
