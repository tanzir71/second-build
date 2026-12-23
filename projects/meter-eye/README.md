# Meter Eye

Reads the blinking light on your electricity meter. Shows what your home draws right now, the units of every day, and how long a prepaid balance lasts.

![A prepaid electricity meter with a display that shows 412.50. A small blue sensor board is taped over its blinking light. Three wires, red, black and yellow, run from it to an ESP32 board on a USB cable and a phone charger. A phone shows a page that says 1,240 W, with a bar for each of the last hours and about Tk 413 left.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $5 to $11 for the board, the sensor and the wires. The cable, the charger and the tape are in a drawer. Time: one hour. Version 0.1. No soldering.

## Why

A prepaid meter tells you the balance when you stand in front of it and press its keys. It does not tell you that the water heater takes two units an hour, or that the money runs out on Friday night.

Every modern meter has a small light that blinks a fixed number of times for each unit. The light is there for testing the meter, and it is on the outside. A sensor that looks at it can count your units and touches nothing inside.

Home Assistant Glow does this, and it needs a Home Assistant server at home. Meter Eye keeps the count on the board and shows it on a page.

## What it does

- Counts the blinks of the meter's light. On most home meters here, 1600 blinks are one unit. You type the number of your own meter.
- Shows the power your home draws right now, in watts. Switch something on and see what it takes.
- Keeps the units of each of the last 24 hours, the last 31 days and the last 12 months.
- With the price of a unit, it shows about what today and each month cost.
- For a prepaid meter: type the balance that the meter shows. The page counts it down and says about how many days it lasts, at the rate of the last week.
- The small light on the board comes on when less is left than the amount you set.
- Throws away light that is not a blink of the meter: a lamp that flickers, sun on the sensor, and the many flips that a cheap sensor makes on each blink.
- Flashes its own light for every blink it counted, so you can see that the sensor sits right.
- Saves the count every minute. A power cut loses a minute of counting at most.
- Changes need a six-digit key that the board shows only over USB.

## What it cannot do

- It counts what the meter's light shows. It is not the meter. Your bill and your balance are what the meter says.
- The money is a rough figure. It uses one price for every unit. Real bills have steps, a demand charge, VAT and meter rent. So the page says "about".
- It cannot see a recharge. Type the new balance after each one.
- The board has to sit at the meter, with a socket and your Wi-Fi in reach. In many buildings the meters are together downstairs. Then this is not for you, unless there is a socket and Wi-Fi there.
- An old meter with a turning disc has no blinking light. It does not work on those.
- A sensor board with a photoresistor is slower than one with a photodiode, and may miss very short blinks. We have measured neither on a real meter.
- A strong lamp or the sun on the sensor blinds it. It needs dark tape all around. The page says so when the sensor sees light all the time.
- In a power cut the board is off, and so is the meter. When the power returns the board takes a few seconds to start, and the blinks in those seconds are missed.
- After a power cut it needs the internet once, to learn the time. Until then it counts, and puts the units on the hour before the cut.
- The board stores blinks, not units. If you change the number of the meter later, the old counts are read with the new number.
- Days begin at midnight in one fixed time zone, set in config.h. It knows no summer time.
- Anyone on your Wi-Fi can open the page and see how much power your home draws. That also shows when nobody is home.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Do not open the meter, and do not touch its terminals or its seal. Everything here stays on the outside of the front cover.
- The meter belongs to the power company. Cover only the small light, with tape that comes off clean. Leave the display, the keys and the seal free. If the company's people ask you to take it off, take it off.
- Connect the sensor to the pin marked 3V3, not to VIN or 5V. On 5 volts its output is more than the board's pin is made for.
- Meters often sit in a stairwell or outside. Keep the board and the charger dry, and out of reach of children.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The key is six digits and the page is not encrypted. It stops family and guests from changing the settings by mistake. It is not a lock against someone who attacks your Wi-Fi.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins, with its pins fitted | 1 | $4 to $7 | Ask the shop if the pins are already soldered on. Most are sold that way. | A 38 pin ESP32 board. Find the pins by the names printed next to them. |
| Light sensor board with a photodiode and a small screw | 1 | $0.70 to $2 | A small blue board with three or four pins: VCC, GND, DO and sometimes AO. The part that sees light looks like a small clear or black LED. The chip on it is an LM393. Sold as "photodiode sensor module". | The same board with a photoresistor: a flat disc with a wavy line on it. Sold as "LDR sensor module". It is slower, and may miss very short blinks. |
| Jumper wires, socket to socket, 20 cm | 3 from a pack | $0.50 to $1.50 | Also sold as "female to female". A socket on both ends. They fit the pins of the board and the pins of the sensor. |  |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 | $0 to $2 | Most of these boards take micro USB. It has to carry data for the first step. Many cables only charge. A long one lets the charger sit further from the meter. |  |
| Phone charger, 5 V | 1 | $0 to $3 | Any old one. It stays at the meter. |  |
| Dark tape | a few pieces | $0 to $1 | Black electrical tape. It holds the sensor and keeps other light out. | A lump of reusable putty around the sensor, with tape over it. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone to open the page, a phone torch, to try the sensor.

## Wiring

### ESP32 board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| 3V3 | Light sensor board: VCC | red | not VIN: the sensor has to run on 3.3 volts |
| GND | Light sensor board: GND | black |  |
| GPIO 27 | Light sensor board: DO | yellow | printed as D27. The pin AO, if there is one, stays empty |

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/meter_eye/meter_eye.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The parts side by side: a phone charger, a short USB cable, an ESP32 board, a small blue light sensor board and three jumper wires in red, black and yellow.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set", shows "key for changes" with six digits, and says "meter: 1600 blinks for one unit". Write the key down.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Connect the sensor

About 5 minutes.

1. Unplug the board from USB.
2. Push three wires onto the pins of the sensor board and onto the pins of the ESP32 board, as in the table.
3. Plug the board in again. In the Serial Monitor type: status
4. Shine a phone torch on the sensor and type status. Cover the sensor with a finger and type status again.

**Check:** With the torch it says "sensor: sees LIGHT now". Covered, it says "sees dark now". The small light on the sensor board itself goes on and off as well.

It never changes: turn the small screw on the sensor board, a quarter turn at a time. Check that the yellow wire is on D27. It is the wrong way round, dark with the torch: set LIGHT_IS_LOW to 0 in config.h and upload again.

### 4. Read your meter

About 5 minutes.

1. Go to the meter. Find the small red light that blinks, and the number printed next to it, such as 1600 imp/kWh.
2. Open the board's page on your phone. Under "The meter" type that number.
3. Type the price of a unit. A good figure is your last recharge or bill, divided by the units it gave.
4. Type the key at the bottom of the page and press Save.

**Check:** The page says "Saved." and shows the number you typed.

There is no blinking light: an old meter with a turning disc has none. This project does not work on it.

### 5. Fix the sensor on the meter

About 15 minutes.

1. Plug the board into a charger near the meter.
2. Hold the sensor so that the part that sees light sits right on the meter's blinking light. Tape it there with dark tape, all around, so that no other light gets in.
3. Do not cover the display, the keys or the seal.
4. Turn the screw on the sensor board until its own small light is off between the blinks, and flashes with each blink of the meter.
5. Now watch the small light on the ESP32 board.

![A prepaid electricity meter with a display that shows 412.50. A small blue sensor board is taped over its blinking light. Three wires, red, black and yellow, run from it to an ESP32 board on a USB cable and a phone charger. A phone shows a page that says 1,240 W, with a bar for each of the last hours and about Tk 413 left.](images/hero.webp)

**Check:** The light on the ESP32 board flashes once for every blink of the meter. After two blinks the page shows a number of watts.

The board's light flickers fast: the sensor sees light all the time. Turn the screw the other way and add tape. No flash at all: turn the screw slowly while the meter blinks, or move the sensor a little.

### 6. Check the count

About 10 minutes.

1. Switch on something you know, such as an iron or a kettle of 1000 W, and look at the page.
2. Note "counted since the board started" on the page. Count the meter's blinks by eye for one minute. Look at the page again.

**Check:** The watts go up by about the power of the thing you switched on. The page counted as many blinks as you did.

It counted more than you: light gets in from the side. Add tape. It counted fewer: the sensor is not right over the light, or it is the slow kind with a photoresistor.

### 7. For a prepaid meter: set the balance

About 5 minutes.

1. Read the balance from the meter. Type it under "Prepaid balance" and press "Count down from here".
2. Under "The meter" set "Warn when less than this is left".
3. After every recharge, type the new balance.

**Check:** The top of the page shows "Left on the meter". After one whole day it also says how many days that lasts.

## The sums

One blink is one unit divided by the number on the meter. With 1600, one blink is 0.625 watt-hours.

The power is 3,600,000 divided by the number on the meter, divided by the seconds between two blinks. With 1600 and 2.25 seconds that is 1000 W.

While no blink comes, the power can only be lower than one blink in the time waited so far. So the number on the page falls slowly when you switch something off.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## How it tells a blink from other light

A blink is light that lasts between 1.5 thousandths of a second and half a second.

Dark for less than 15 thousandths of a second in the middle of light does not end it. That joins the many flips of the sensor into one blink. It also joins the flicker of a lamp into one long light, which is thrown away.

Blinks that come faster than 25,000 W would make them are thrown away.

Every change of the sensor is noted with its time by an interrupt. So nothing is lost while the board is busy with the page.

## What it saves, and when

The total is saved once a minute, if it has changed. The whole book, with the hours, the days and the months, is saved once an hour and after a change on the page.

That keeps the wear on the board's memory low: by our sums it lasts for decades.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick meter-eye. It shows a made-up home that draws 1,240 W, with Tk 413 left.

## Problems

| What you see | What to do |
| --- | --- |
| The watts jump up and down | That is your home. A fridge or a pump starts and stops. The number comes from the last two blinks. |
| It says "Waiting for two blinks" | After a start it needs two blinks to know the power. With little in use that takes a minute or more. |
| It shows 0 W | No blink for ten minutes. Either nothing is switched on, or the sensor has come off. Look at "The sensor" on the page. |
| It says the sensor sees light all the time | Turn the screw on the sensor board until its own light is off between the blinks. Put dark tape all around it. |
| "Thrown away" keeps rising | Other light reaches the sensor, mostly a lamp that flickers. A few are normal. Add tape. |
| The count is lower than the meter's | The sensor does not sit right over the light, or it is the slow kind. The time when the board had no power is also missing. |
| The money left does not match the meter | It is a rough figure, with one price for every unit. Type the balance again, and change the price until the two stay close. |
| The days and the months are empty | The board does not know the time yet. It needs the internet once after each start. The count itself goes on. |
| Units are on the wrong day | Check UTC_OFFSET_MINUTES in config.h. After a power cut, the units until the internet is back go on the hour before the cut. |
| The small light on the board stays on | Less money is left than the amount you set as a warning. The light goes dark for a moment with each blink. |
| The Wi-Fi does not reach the meter | The board still counts, but you cannot open its page. Move the router, or add a Wi-Fi repeater. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| metereye.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The counting rules | Passed | 143 checks on a computer. 124 runs with loads from 8 W to 13,800 W on four kinds of meter, a sensor that flips many times on each blink, a lamp that flickers 100 and 120 times a second, light all the time, a busy board, three hours without a break, 400 days sorted into hours, days and months, and the prepaid money |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: a day with its bars, 31 days, three months, the money left, and no sideways scrolling |
| On a real board, with a torch as the meter | Open | Not done yet |
| On a real meter, against a count by eye | Open | Not done yet |
| A month against the meter's own units | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/meter_eye/meter_eye.ino](firmware/meter_eye/meter_eye.ino) | The program for the board |
| [firmware/meter_eye/config.h](firmware/meter_eye/config.h) | The number of the meter, the time zone and the pin |
| [firmware/meter_eye/meter_logic.h](firmware/meter_eye/meter_logic.h) | The rules: what a blink is, the watts, the hours, days and months, and the money |
| [firmware/meter_eye/page.h](firmware/meter_eye/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page a phone sees |
| [test/test_meter.cpp](test/test_meter.cpp) | 143 checks of the rules |
| [test/state.json](test/state.json) | What the pretend board answers |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |
| [Photodiode sensor module, 4 pins](https://store.roboticsbd.com/sensors/2378-4pin-photodiode-sensor-module-robotics-bangladesh.html) | Tk 95 | RoboticsBD, Bangladesh |
| [LDR sensor module, the slower kind](https://store.roboticsbd.com/sensors/823-optical-sensitive-resistance-light-detection-photosensitive-ldr-sensor-module-robotics-bangladesh.html) | Tk 78 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to socket, 40 pieces](https://othoba.com/20-pcs-male-to-male-male-to-female-female-to-female-jumper-wire-connection-wire-for-breadboard-20-cm-254mm-40pcs-female-female-robotronicsbd-970583) | Tk 160 | Othoba, Bangladesh |

## Sources

- [Home Assistant Glow](https://github.com/klaasnicolaas/home-assistant-glow): The idea: a photodiode board on the meter's light, read by an ESP32
- [OpenEnergyMonitor, introduction to pulse counting](https://docs.openenergymonitor.org/electricity-monitoring/pulse-counting/introduction-to-pulse-counting.html): What the light of a meter means, and how blinks become units and watts
- [Arduino core for the ESP32, GPIO](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/gpio.html): Noticing every change of the sensor with an interrupt
- [Texas Instruments, LM393 data sheet](https://www.ti.com/lit/ds/symlink/lm393.pdf): The chip on the sensor board. It has no hold of its own, which is why its output flips many times
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
