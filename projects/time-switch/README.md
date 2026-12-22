# Time Switch

Switches a low-voltage lamp, fan or pump on and off at the times you set. No app, no account, no cloud.

![An ESP32 board on a USB cable to a white charger, with three wires to a blue relay module. A black power adapter feeds a strip of small lights that are lit. One of its two wires runs through the two screws of the relay. A phone shows a page called Time Switch: On, next: off in 3 h 18 min, and two times: 18:00 on and 23:00 off.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $5 to $11 for the board, the relay and the wires. The cable and the charger are in a drawer. Time: one hour. Version 0.1. No soldering.

## Why

Smart plugs want an app and an account, and many stop working when the maker's servers do. The free programs that replace all that, such as Tasmota, are very good, but you have to open a device and flash it.

This is the small case built from nothing: one board, one relay, one page. The times live in the board. Nothing leaves your home but the question what time it is.

It is for low voltage: garden lights and light strips on 12 volts, a USB fan, a small pump, or the power of a router that needs a fresh start every night.

## What it does

- Keeps up to ten times a week. Each time says on or off, and on which days.
- Gets the time from the internet and keeps it by itself between two looks.
- After a power cut it goes back to what the list says for that hour, as soon as it knows the time.
- A press on the page, or on the BOOT button, switches by hand. That holds until the next time in the list.
- "On for 30 minutes" switches on and off again by itself.
- Another program on your network can switch it with one web request, with the key.

## What it cannot do

- Low voltage only. We suggest at most 30 volts and 2 amperes. The relay itself is marked for more, but this open board with bare metal under it is not a safe way to switch mains.
- It needs the internet once after every start, to learn the time. Until then the switch stays off and the times wait. Switching by hand works at once.
- The time zone is a fixed number of hours. Where clocks change in spring and autumn, you change it by hand.
- One board is one switch.
- A relay clicks when it switches. You hear it in a quiet room.
- A time is carried out within a few seconds of its minute, not on the second.
- Nobody has run it on a real board yet.
- The page is in English only so far.

## Safety

- Never put mains power on this relay: no wall lamp, no room fan, no heater. For those, buy a ready-made timer plug or smart plug with a safety mark.
- Do not switch anything that can do harm when it comes on with nobody there: things that get hot, and motors that can catch a hand.
- Unplug the thing's own power adapter from the wall before you touch its wire. Cut and join only on the low-voltage side, between the adapter and the thing.
- Keep the two bare ends at the relay's screws short, so they cannot touch each other. Close the box when it works.
- The key is six digits and the page is not encrypted. It stops family and guests from changing the list by mistake. It is not a lock against someone who attacks your Wi-Fi.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins, with its pins fitted | 1 | $4 to $7 | Ask the shop if the pins are already soldered on. Most are sold that way. | A 38 pin ESP32 board. Find the pins by the names printed next to them. |
| Relay module, 1 channel, 5 V, with a jumper marked H and L | 1 | $0.60 to $2 | A small blue box on a board, with three pins on one side and three screws on the other. Take the kind with a jumper marked H and L. | A module without the jumper, if the shop says it switches on a high signal. |
| Jumper wires, socket to socket, 20 cm | 1 pack, 3 used | $0.50 to $1.50 | Also sold as "female to female". A socket on both ends. |  |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 | $0 to $2 | Most of these boards take micro USB. It has to carry data for the first step. Many cables only charge. |  |
| Phone charger, 5 V | 1 | $0 to $3 | Any old one. The board takes very little. | A USB socket on a power strip or on your router. |

### The thing to switch

Yours. It keeps its own power adapter.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| A thing that runs on 5 to 24 V from its own adapter | 1 | $0 | A 12 V light strip, garden lights, a USB fan, a small pump, a router. Read the adapter: the line "output" must say 30 V or less. |  |
| A pair of DC plug adapters with screws, if you do not want to cut the wire | 1 pair | $0.30 to $1.50 | Shops for security cameras have them: a round plug and a round socket, each with two screws. We did not look up a price. | Cutting one of the two wires and stripping both ends. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a small screwdriver for the two screws of the relay, scissors or a knife, to cut one wire and make its ends bare, a phone to open the page.

## Wiring

### ESP32 board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 26 | Relay module: IN | yellow | printed as D26, G26 or 26 |
| VIN | Relay module: VCC or DC+ | red | printed as VIN or 5V. The relay needs 5 volts, not 3.3 |
| GND | Relay module: GND or DC- | black |  |

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. If you do not live in Bangladesh, set ZONE_HOURS in config.h to your hours east of Greenwich. You can also change it later over USB.
3. Open firmware/time_switch/time_switch.ino, pick "ESP32 Dev Module" and press Upload.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The parts to buy, side by side: an ESP32 board, a blue relay module with three pins and three screws, and three jumper wires.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set" and "clock: not set".

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page. Some seconds later status shows the right day and time after "clock".

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Fit the relay

About 10 minutes.

1. Unplug the board. Set the small jumper on the relay module to H.
2. Push three socket-to-socket wires onto the relay's three pins: red on VCC, black on GND, yellow on IN.
3. Push the other ends onto the board's pins: red on VIN, black on the GND next to it, yellow on the pin marked D26 or 26.
4. Plug the board in. Press the BOOT button once, wait, and press it again.

**Check:** At the first press the relay clicks and its small light comes on. At the second press it clicks again and the light goes out.

The relay is on when the page says Off: the jumper is on L, or your relay works the other way round. Set RELAY_ON_HIGH to 0 in config.h and upload again. No click: red has to be on VIN, not on 3V3.

### 4. Put the relay into the wire

About 15 minutes.

1. Unplug the thing's power adapter from the wall.
2. Between the adapter and the thing run two wires. Cut one of them, either one. Make 7 mm bare at both new ends and twist each.
3. Put one end under the relay's middle screw, COM, and the other under the screw marked NO. Tighten both and pull gently on each wire.
4. If you have the pair of plug adapters with screws, you cut nothing: join the two minus screws with one wire, and run plus through COM and NO.
5. Plug the adapter in again. Press BOOT.

![An ESP32 board on a USB cable to a white charger, with three wires to a blue relay module. A black power adapter feeds a strip of small lights that are lit. One of its two wires runs through the two screws of the relay. A phone shows a page called Time Switch: On, next: off in 3 h 18 min, and two times: 18:00 on and 23:00 off.](images/hero.webp)

**Check:** The thing is off until you press BOOT. Then it comes on. Press again and it goes off.

It is on when the relay is off: the wire is under NC, not NO. Move it. It never comes on: one of the two ends is not held by its screw.

### 5. Set the times

About 10 minutes.

1. On a phone on the same Wi-Fi, open http://timeswitch.local or the number that status showed.
2. Type the key at the bottom. Status shows it.
3. Add a time: for example 18:00, Switch on, every day. Add a second one: 23:00, Switch off.
4. To try it now, add a time two minutes from now and wait.

**Check:** The page lists your times and says when the next one comes. At that minute the relay clicks.

The page says "The board has no time yet": the Wi-Fi has no internet, or it blocks the time service. The clock is some hours off: send zone and your hours east of Greenwich, such as zone 5.5

## The commands over USB

status shows the Wi-Fi, the key, the clock and the switch.

on and off switch by hand. zone and a number sets your hours east of Greenwich: zone 6, zone 5.5, zone -3.

wifi asks for the name and password of your Wi-Fi. restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Switch it from another program

Any program on your network can switch it with one request. With curl: curl -d "to=on&key=123456" http://timeswitch.local/api/switch

to can be on, off or toggle. minutes=30 in place of to switches on for half an hour.

http://timeswitch.local/api/state gives the switch, the clock and the list as JSON, with no key.

## Restart a router every night

Many routers get slow after weeks. A short power cut at four in the morning cures that.

Put the router's low-voltage wire under COM and NC, not NO. Then the router has power while the relay rests, also when the board is off.

Add two times: 04:00 on and 04:01 off. Here "on" means: the relay pulls and the router is off for one minute.

The board loses its Wi-Fi for that minute. It keeps the time by itself and switches back.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick time-switch. It shows a switch that is on, with three times.

## Problems

| What you see | What to do |
| --- | --- |
| timeswitch.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| It switched by itself right after you added or removed a time | That is how it works: the switch always takes what the newest time in the list says, unless you pressed by hand after it. |
| After a power cut it stays off | It waits for the time. If the router takes long to start, the board gets the time some minutes later and then switches. |
| The light on the board blinks | No Wi-Fi, or no time yet. Send status over USB. |
| The time is one hour off for half of the year | Your country moves its clocks. Send zone with the new number when it does. |
| The relay chatters or the board starts again when it switches | The charger is too weak or the cable too long. Use another one. |
| The list is full | Ten times is the most. One time can cover several days: pick the days when you add it. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The list of times and the switch | Passed | 83 checks on a computer: times and zones as people type them, weekdays only, a press by hand that holds until the next time, on for a while, a start after a power cut, and 300 random lists walked minute by minute for two weeks |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: on, off by hand, on for a while, no time yet, and an empty list. Adding and removing a time send the right request |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On a real board: the relay, and the time from the internet | Open | Not done yet |
| A month of switching without a miss | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/time_switch/time_switch.ino](firmware/time_switch/time_switch.ino) | The program for the board |
| [firmware/time_switch/config.h](firmware/time_switch/config.h) | The pin, your time zone, and which way round your relay works |
| [firmware/time_switch/switch_logic.h](firmware/time_switch/switch_logic.h) | The rules: the list of times, and what the switch does when |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_switch.cpp](test/test_switch.cpp) | 83 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |
| [Relay module, 1 channel, 5 V](https://store.roboticsbd.com/electronics-module/702-1-channel-5v-relay-board-module-robotics-bangladesh.html) | Tk 80 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to socket, 40 pieces](https://othoba.com/20-pcs-male-to-male-male-to-female-female-to-female-jumper-wire-connection-wire-for-breadboard-20-cm-254mm-40pcs-female-female-robotronicsbd-970583) | Tk 160 | Othoba, Bangladesh |

## Sources

- [ESP-IDF, system time](https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/system/system_time.html): Getting the time from the internet and keeping it
- [NTP Pool Project](https://www.ntppool.org/en/use.html): The time service the board asks unless you change it
- [Tasmota, timers](https://tasmota.github.io/docs/Timers/): The idea: a switch that keeps its own times and needs no cloud. No code was taken from it
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
