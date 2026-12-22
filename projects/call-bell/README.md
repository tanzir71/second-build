# Call Bell

Press a button at the gate or by a bed, and a bell rings in another room. Two boards that talk by radio, with no Wi-Fi and no wire between them.

![Two small ESP32 boards, some distance apart. Each stands on three short wires that run to a small round buzzer. Curved lines between the boards show the call going from one to the other.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $9 to $18 for both ends. Two chargers and two cables are extra. Time: one hour. Version 0.1. No soldering.

## Why

Someone at the gate. A parent who is ill in bed. A shop counter with the owner in the back room. All need a way to call. A wired bell needs a cable through the walls.

Wireless bells from the market are cheap. But when the button's battery is empty or the bell is out of reach, nobody knows. You press, and nothing happens.

Call Bell tells you. The board that rings answers the board that was pressed, and a light shows the answer. When no answer comes, the light flickers, and you know to knock or to shout.

Both ends are the same, so either can ring the other. The boards talk to each other directly, with the radio they have built in. There is no router between them.

## What it does

- Press the button on one board, and the other gives three beeps.
- The light on your board stays on for a moment when the other end has heard you.
- It flickers, with two chirps, when nobody answered after five tries in one second.
- Works both ways. The person inside can ring back: I am coming.
- Each board says a short hello every ten seconds. When the other end has been silent for half a minute, the light winks every two seconds.
- A larger button on a cable, such as a bell push at the gate, can be added with no soldering.

## What it cannot do

- Nobody has measured how far it reaches. Walls and metal doors cut the reach down. Test it in your house before you fix anything in place.
- The buzzer is small. Expect to hear it in the room it is in, not through the whole house.
- Anyone near you with the same program and your house number can ring your bell. It cannot open or switch anything, so that is all they can do.
- Both boards need power all the time. It is not made for batteries, because the radio listens all the time.
- The board at the gate has to stay dry. This guide has no rainproof box.
- Nobody has run it on real boards yet.

## Safety

- Do not make it the only way to call for help for someone who is seriously ill. Radio can fail, and so can the power. Keep a phone or a hand bell within reach.
- It uses 5 volts from a phone charger and nothing else. Never connect it to the wires of a mains door bell. An old bell push can be used only after it is taken off the mains wiring completely.
- Keep the board and the charger at the gate out of the rain.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins, with its pins fitted | 2 | $8 to $14 | Ask the shop if the pins are already soldered on. Buy two of the same kind. | 38 pin ESP32 boards. Find the pins by their names: 3V3, GND, 26 and 25. |
| Active buzzer module, 3 pins | 2 | $0.80 to $2 | It makes its own tone when its signal pin is switched. The pins are marked VCC, I/O and GND. | A buzzer module from another kit. |
| Jumper wires, socket to socket, 20 cm | 1 pack, 6 used | $0.50 to $1.50 | Also sold as "female to female". A socket on both ends. |  |

### From a drawer

One of each for each board.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 2 | $0 to $4 | One of them has to carry data, to put the program on. Many cables only charge. |  |
| Phone charger, 5 V | 2 | $0 to $6 | Any old ones. | A power bank, so the bell works in a power cut. Some power banks switch off when this little power is used. |

### A bigger button, if you want one

For a bell push on a cable. Step 5 uses these.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| Bell push, the kind for a wired door bell | 1 | $0.30 to $1.50 | Any switch that closes while you press it. | Any push button with two screws or two wires. |
| Thin cable with two wires | up to 5 m | $0.50 to $2 | Bell wire or thin speaker wire. | Two wires from an old network cable. |
| Lever connector, 2 holes | 2 | $0.40 to $0.80 | Joins a jumper wire to the cable with a click. | A screw terminal strip. |
| Jumper wires, socket to pin | 2 | $0.10 to $0.50 | The socket goes on the board. The pin goes into the lever connector. |  |

Tools: A computer with the Arduino IDE, once, to put the program on both boards, for the bigger button: a small screwdriver, and a knife to strip the cable.

## Wiring

### Each ESP32 board. Both get the same three wires

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 26 | Buzzer module: I/O or S | yellow | printed as D26, G26 or 26 |
| 3V3 | Buzzer module: VCC or + | red |  |
| GND | Buzzer module: GND or - | black |  |

### Only for the bigger button, on one board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 25 | Bell push, through the cable: one wire | blue | printed as D25, G25 or 25 |
| GND | Bell push, through the cable: the other wire | black | the board has a second GND pin |

## Build

### 1. Put the program on both boards

About 20 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/call_bell/config.h. Change HOUSE_NUMBER to a number of your own, from 1 to 65535. It keeps your bell apart from a neighbour's.
3. Open firmware/call_bell/call_bell.ino, pick "ESP32 Dev Module" and press Upload.
4. Unplug the board, plug in the second one and press Upload again. Both get the same program.
5. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The parts for both ends, side by side: two ESP32 boards, two small buzzer modules and six short wires with a plug on each end.](images/exploded.webp)

**Check:** It answers with your house number and "the other side: not heard since this board started", because the first board has no power now.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Try it on the table

About 5 minutes.

1. Give both boards power, a metre apart: one from the computer, one from a charger.
2. Next to the USB socket are two small buttons. One is marked BOOT. That is your bell push for now. The other one, EN, restarts the board.
3. Press BOOT on one board and watch the small light on both.

**Check:** The light on the board you pressed comes on for a second or two. The light on the other board comes on for two seconds. There is no sound yet.

The light on your board flickers for three seconds: the other board did not answer. Check that both have power and the same HOUSE_NUMBER.

### 3. Fit the buzzers

About 10 minutes.

1. Unplug both boards.
2. Push three wires onto the pins of a buzzer module: red on VCC, black on GND, yellow on I/O.
3. Push the other ends onto the board's pins from below: red on 3V3, black on GND, yellow on the pin marked D26 or 26. The names are printed next to the pins.
4. The board now stands on the three plugs, like on three legs. Do the same with the second board.
5. Give both boards power again.

![Two small ESP32 boards, some distance apart. Each stands on three short wires that run to a small round buzzer. Curved lines between the boards show the call going from one to the other.](images/hero.webp)

**Check:** Each buzzer gives one short beep when its board gets power. Press BOOT on one board, and the other gives three beeps.

The buzzer sounds all the time and stops only for a moment: your module works the other way round. Set BUZZER_ON to LOW in config.h and upload again. No sound at all: check red and black, then type beep in the Serial Monitor.

### 4. Find out how far it reaches

About 10 minutes.

1. Put one board where the bell should ring, on its charger.
2. Take the second board to the other place, on a power bank or to a socket there.
3. Press BOOT in each spot you might use, and watch the light.
4. Flickering means out of reach. Move the board higher, away from metal, or nearer to a window or a door.

**Check:** At the spot you chose, ten presses in a row give a steady light, and someone at the other end hears three beeps each time.

It works only sometimes: set RADIO_CHANNEL in config.h to 6 or 11 on both boards. A busy Wi-Fi nearby can drown the call.

### 5. Add a bigger button, if you want one

About 15 minutes.

1. The BOOT button is small. For a gate, use a bell push on a cable. The board stays inside, in the dry.
2. Strip 1 cm at both ends of the cable. Screw one end to the two screws of the bell push.
3. At the board, push one socket-to-pin wire onto the pin marked D25 or 25, and one onto the second GND pin.
4. Join each of them to one wire of the cable with a lever connector: lift both levers, push in the pin and the bare wire, close the levers.

**Check:** Pressing the bell push rings the other board, the same as BOOT does.

Nothing happens: pull lightly on each wire in the lever connectors. The bare end has to sit under the clamp, not the plastic.

### 6. Put both in place

About 5 minutes.

1. Put each board in a small box with a hole for the cable, so its pins touch nothing. Leave the top of the buzzer free.
2. Tell everyone who will use it what the light means. Steady: they heard you. Flickering, with two chirps: they did not.

**Check:** A week later it still rings, and nobody had to restart a board.

It is silent after a power cut: each board starts again by itself when its power is back. If one does not, look at its charger first.

## What the light and the buzzer say

Light on for a second or two: the other end heard you.

Light flickering for three seconds, with two chirps: nobody answered.

Three beeps, with the light on: someone is ringing you.

A short wink every two seconds: the other end has been silent for more than half a minute.

## How a ring gets through

A press sends a short radio message with your house number. It is sent again every fifth of a second, up to five times, until the other board answers.

The other board answers every copy it hears, and rings only once.

The messages are not secret and not signed. That is fine for a bell. It would be wrong for a lock.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Problems

| What you see | What to do |
| --- | --- |
| The light flickers and the board chirps twice | Nobody answered. The other board has no power, is out of reach, or has another HOUSE_NUMBER or RADIO_CHANNEL. |
| A short wink of the light every two seconds | This board has not heard the other one for more than half a minute. Check the other board's power. |
| The buzzer never stops | Your buzzer module sounds when its pin is low. Set BUZZER_ON to LOW in config.h and upload again, on both boards if both do it. |
| It rings by itself | A neighbour uses the same HOUSE_NUMBER: choose another. Or the cable to the bell push picks up noise: keep it under 5 metres and away from mains cables. |
| The bell rang, but the light at the button flickered | The ring arrived and the answer got lost on the way back. It is rare. The bell did ring. |
| Pressing does nothing at all | You may be pressing EN, which restarts the board. BOOT is the other button. |
| The board falls over on its wires | Tape the three wires to the table or to the inside of the box, a finger's width from the board. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The rules | Passed | 254 checks on a computer with two and three pretend boards: a clean ring, lost messages, a lost answer that must not ring twice, nobody there, a neighbour's number, rubbish from the air, hello and silence, the board's clock starting again from zero, and a hundred rings over a radio that loses one message in three |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| Two real boards on a table | Open | Not done yet |
| How far it reaches, through walls | Open | Not done yet |
| A week in use | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/call_bell/call_bell.ino](firmware/call_bell/call_bell.ino) | The program, the same for both boards |
| [firmware/call_bell/config.h](firmware/call_bell/config.h) | House number, pins and radio channel |
| [firmware/call_bell/bell_logic.h](firmware/call_bell/bell_logic.h) | The rules: send again, answer, ring once |
| [test/test_bell.cpp](test/test_bell.cpp) | 254 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |
| [Active buzzer module](https://store.roboticsbd.com/audio-voice-piezo-buzzer-speech-module/2301-active-buzzer-module-robotics-bangladesh.html) | Tk 52 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to socket, 40 pieces](https://othoba.com/20-pcs-male-to-male-male-to-female-female-to-female-jumper-wire-connection-wire-for-breadboard-20-cm-254mm-40pcs-female-female-robotronicsbd-970583) | Tk 160 | Othoba, Bangladesh |
| [Jumper wires, socket to pin, 20 pieces](https://store.roboticsbd.com/cables-wire/2640-male-to-female-jumper-wires-20-pcs-20cm-robotics-bangladesh.html) | Tk 55 | RoboticsBD, Bangladesh |
| [Bell push switch, Walton Classic](https://www.ula.com.bd/product/walton-classic-series-calling-bell-switch) | Tk 149 | ULA, Bangladesh |
| [Lever connector](https://store.roboticsbd.com/home-automation-robotics-bangladesh/1775-224-wago-221-compatible-electrical-connectors-wire-block-clamp-terminal-robotics-bangladesh.html) | Tk 25 | RoboticsBD, Bangladesh |

## Sources

- [Espressif, ESP-NOW](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/network/esp_now.html): How two boards send short messages to each other with no Wi-Fi network
- [PicoKeys](https://www.picokeys.com): The idea behind this project: a board that anyone can buy, and software that gives it a job. No code was copied

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
