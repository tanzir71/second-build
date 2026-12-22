# Plant Water

Waters one pot when its soil is dry. It stops by itself when the water does not arrive, so an empty tank or a fallen tube does no harm.

![A plant in a clay pot, with a dark soil sensor standing in the soil. Next to it a glass jar of water with a small white pump in it. A clear tube runs from the pump over the rim into the pot. In front lie an ESP32 board on a USB cable to a white charger, a blue relay module, and two small connectors with orange levers, joined by thin red, black, yellow and orange wires. A phone shows a page called Plant Water: Soil 48 %, fine, waters below 35 %, pump runs 5 seconds, and the last two waterings.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $9 to $22 for the parts to buy. The cable, the charger, a jar and a saucer are at home. Time: two hours. Version 0.1. No soldering.

## Why

A pot on a balcony dries out in two hot days. A week away from home is enough to lose a plant.

Ready-made watering sets work on a timer. A timer waters in the rain and waters a pot that is still wet. This one measures the soil and waters only when it is dry.

The usual home-made version has a fault: when the tank is empty or the tube falls out, it pumps again and again. Ours looks at the soil after each watering. If three waterings in a row change nothing, it stops and tells you.

## What it does

- Reads the soil once a second and takes the middle of nine readings, so one jump does not start the pump.
- Runs the pump for a few seconds when the soil is below the level you set. Then it waits, so the water can spread.
- Looks twenty minutes later whether the soil got wetter. After three waterings that did not, it stops until you say: go on.
- Never waters more often than you allow: a shortest time between two waterings, and a most for 24 hours.
- Does not water at all while the sensor gives no reading, and not before you have shown it dry and wet.
- Works with no Wi-Fi and no internet. With Wi-Fi it has a page with the soil now, the last 24 hours and the last waterings.
- Waters by hand from the page, or when you hold the BOOT button for one second.
- Switches the pump off by a second clock inside the chip, even if the program is stuck.

## What it cannot do

- Nobody has run it on a real board yet. The rules are checked on a computer. The pump, the sensor and the wiring are not.
- The pump takes its power from the same charger as the board. A weak charger can make the board start again when the pump starts. The board notices that and stops after the second time. Then the pump needs its own batteries: see the notes.
- One board waters one pot. The sensor measures one spot in it.
- The number is not the share of water in the soil. 0 is the sensor in air and 100 is the sensor in water. What is right for your plant you find by watching it for a week.
- The board has no clock. It cannot water at seven in the morning, only when the soil is dry.
- After a power cut it has forgotten its list of waterings. It waits one full waiting time before it waters on its own again.
- Cheap soil sensors are open at the edges and can fail after some months in wet soil. The board then stops watering, because the reading is gone or stays the same.
- How much water one run gives is not measured. We expect about 100 to 170 mL in five seconds from this kind of pump. Measure yours with a cup.
- The page is in English only so far.

## Safety

- Keep water away from everything but the pump, the tube and the lower part of the sensor. Put the board, the relay, the connectors and the charger higher than the jar, in a dry box. Let each wire hang down a little before it goes up to the board, so drops fall off instead of running along it.
- Push the sensor into the soil only up to the line printed on it. The parts above the line must stay dry.
- Keep the end of the tube higher than the water in the jar. If it is lower, the water keeps running by itself after the pump stops, and the jar empties into the pot.
- Start with a small jar, one litre or less, and stand the pot in a saucer. Then the worst case is one litre of water in the wrong place.
- Run it for a week while you are at home before you trust it for a week away.
- This build is for 5 volts only. Do not put mains power, or a mains pump, on this relay.
- The pump is cooled by the water. Do not run it dry for long.
- The key is six digits and the page is not encrypted. It stops family and guests from starting the pump by mistake. It is not a lock against someone who attacks your Wi-Fi.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins, with its pins fitted | 1 | $4 to $7 | Ask the shop if the pins are already soldered on. Most are sold that way. | A 38 pin ESP32 board. Find the pins by the names printed next to them. |
| Capacitive soil moisture sensor, with its 3-wire cable | 1 | $1.20 to $3 | A long dark board marked "Capacitive Soil Moisture Sensor v1.2" or v2.0. Not the kind with two bare metal legs: those rust away in weeks. |  |
| Relay module, 1 channel, 5 V, with a jumper marked H and L | 1 | $0.60 to $2 | A small blue box on a board, with three pins on one side and three screws on the other. Take the kind with a jumper marked H and L. | A module without the jumper, if the shop says it switches on a high signal. |
| Mini water pump, 3 to 6 V, the kind that sits under water | 1 | $0.80 to $2.50 | A white plastic pump as big as a thumb, with a red and a black wire. | A 5 V USB pump, if you are ready to cut off its plug and strip the two wires. |
| Soft clear tube that fits the pump, 1 m | 1 | $0.30 to $1.50 | Shops often sell it next to the pump. Aquarium shops have it too. Take the pump with you to try the fit. | Aquarium air tube, if it fits tightly over the pump's outlet. |
| Lever connector, 3 holes | 2 | $0.40 to $1 | A small clear block with orange levers. Open a lever, push a wire in, close the lever. | A connector with more holes. The spare holes stay empty. |
| Jumper wires, socket to pin, 20 cm | 1 pack, 4 used | $0.40 to $1.50 | Also sold as "male to female". A socket on one end and a pin on the other. |  |
| Jumper wires, socket to socket, 20 cm | 1 pack, 1 used | $0.50 to $1.50 | Also sold as "female to female". |  |
| Jumper wires, pin to pin, 20 cm | 1 pack, 1 used | $0.40 to $1.50 | Also sold as "male to male". Many shops sell one mixed pack with all three kinds. | A 10 cm piece of any thin wire with 1 cm bare at both ends. |

### From home

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 | $0 to $2 | Short and thick is best here. It has to carry data for the first step. Many cables only charge. |  |
| Phone charger, 5 V, 2 A or more | 1 | $0 to $4 | Read the small print on it: it should say 2 A or 2000 mA, or more. The pump needs a strong one. |  |
| Jar or bottle for the water, and a saucer for the pot | 1 each | $0 to $1 | One litre or less to begin with. |  |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a small screwdriver for the two screws of the relay, scissors or a knife, if the pump's wires need more bare metal, a glass of water, to show the sensor what wet is, a phone to open the page, if you want the page.

## Wiring

### ESP32 board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 34 | Soil sensor, its own cable: AOUT or AO | yellow | printed as D34 or 34 |
| 3V3 | Soil sensor, its own cable: VCC or + | red |  |
| GND | Soil sensor, its own cable: GND or - | black | the GND pin next to 3V3 |
| GPIO 26 | Relay module: IN | orange | printed as D26 or 26. A socket-to-socket wire |
| VIN | Connector A: 5 volts: first hole | red | printed as VIN or 5V. Socket on the board, pin in the connector |
| GND | Connector B: ground: first hole | black | the GND pin next to VIN |

### Relay, pump

| From | To | Wire | Note |
| --- | --- | --- | --- |
| Relay VCC | Connector A: 5 volts: second hole | red | socket on the relay's pin, pin in the connector |
| Relay COM | Connector A: 5 volts: third hole | red | a pin-to-pin wire. COM is the middle screw |
| Relay GND | Connector B: ground: second hole | black | socket on the relay's pin |
| Pump, black | Connector B: ground: third hole | black | the pump's own wire |
| Pump, red | Relay, the screw marked NO: NO | red | the pump's own wire, under the screw |

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/plant_water/plant_water.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The parts side by side: an ESP32 board, a long dark soil sensor, a blue relay module, a small white pump, a coil of clear tube, two connectors with orange levers, and six jumper wires.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set" and "Not set up yet: send dry, then wet".

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Plug in the soil sensor

About 10 minutes.

1. Unplug the board.
2. Push the white plug of the cable into the sensor.
3. Push the three sockets at the other end onto the board's pins: yellow on the pin marked D34 or 34, red on 3V3, black on the GND next to 3V3.
4. If the three sockets sit in one block, push three socket-to-pin wires into the block and use their sockets instead.
5. Plug the board in again. Type: status. Then close a wet hand around the lower part of the sensor and type status again.

**Check:** The line "sensor reads" shows a number between 200 and 3,950. With the wet hand around the sensor it is clearly smaller.

The number is 0 or 4,095, or does not change: a wire sits on the wrong pin. On some cables yellow is not the signal. Go by the names printed on the sensor: AOUT, VCC, GND.

### 3. Show it dry and wet

About 10 minutes.

1. Hold the sensor in the air, dry. Wait ten seconds. Type: dry
2. Stand the sensor in a glass of water, up to the line printed on it and not deeper. Wait ten seconds. Type: wet
3. Leave it in the water and type: status

**Check:** Status says "soil: 100 %" or close to it. In the air, ten seconds later, it says 0 % or close to it.

"The two marks are too close": the sensor was not deep enough in the water, or dry and wet were swapped. Do both again.

### 4. Wire the relay and the pump

About 30 minutes.

1. Unplug the board. Set the small jumper on the relay module to H.
2. Connector A is for 5 volts. Three wires go in: one from the board's VIN pin, one from the relay's VCC pin, and a pin-to-pin wire whose other end goes under the relay's middle screw, COM.
3. Connector B is for ground. Three wires go in: one from the board's GND pin next to VIN, one from the relay's GND pin, and the pump's black wire.
4. The pump's red wire goes under the relay screw marked NO.
5. The pump's wires are thin. Make 1.5 cm of each bare, twist it, and fold it in half before you push it in. Pull gently on every wire: none may come out.
6. One socket-to-socket wire goes from the relay's IN pin to the board's pin D26.
7. Put the pump in a bowl of water with the tube on it, the other end of the tube in the same bowl. Plug the board in. Then hold the BOOT button for one second.

![A plant in a clay pot, with a dark soil sensor standing in the soil. Next to it a glass jar of water with a small white pump in it. A clear tube runs from the pump over the rim into the pot. In front lie an ESP32 board on a USB cable to a white charger, a blue relay module, and two small connectors with orange levers, joined by thin red, black, yellow and orange wires. A phone shows a page called Plant Water: Soil 48 %, fine, waters below 35 %, pump runs 5 seconds, and the last two waterings.](images/hero.webp)

**Check:** With power on, nothing runs. After the button the relay clicks, water moves for five seconds, and the relay clicks again.

The pump runs as soon as the board has power: unplug it. The jumper is on L, or your relay works the other way round: set RELAY_ON_HIGH to 0 in config.h and upload again. The relay clicks but no water moves: check the pump's two wires, and that the pump is under water. The board starts again when the pump starts: use a stronger charger and a shorter cable, or see the note about batteries.

### 5. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page. You can skip this step: the watering works without Wi-Fi.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 6. Set it up at the plant

About 30 minutes.

1. Stand the pot in a saucer. Push the sensor into the soil up to its line, about 5 cm from where the water will land.
2. Put the pump in the jar and fill the jar. Lead the tube into the pot. Its end must be higher than the water in the jar.
3. Put the board, the relay and the connectors in a dry box, higher than the jar.
4. Hold the tube over a cup and press "Water now" on the page, or hold BOOT for a second. Look how much water one run gives. Change the seconds on the page until it is about one tenth of what the pot holds.
5. Water the plant the way you always do, and read the number on the page an hour later. That is "wet enough". Set "Water when the soil is below" to about 15 less. Change it over the next days as you watch the plant.

**Check:** After a watering by hand the page says "Watered. The water is spreading." and, twenty minutes later, shows a higher number than before.

Water keeps running after the pump stops: the end of the tube is lower than the water in the jar. Lift it. The number does not rise after a watering: move the sensor closer to where the water lands.

## The commands over USB

status shows the Wi-Fi, the key, what the sensor reads, the settings and what the board is doing.

dry and wet save what the sensor reads right now as the two ends of the scale.

below 35 sets the level under which it waters. seconds 5 sets how long the pump runs. gap 60 sets the minutes between two waterings. most 6 sets the most waterings in 24 hours.

water runs the pump once. go lets it carry on after it has stopped. wifi asks for the name and password of your Wi-Fi. restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar. We did not look up prices for the tube and for pin-to-pin wires.

## If the board starts again when the pump starts

A small motor takes a short, strong pull of power when it starts. On a weak charger or a long thin cable the board's power dips, and the board starts again.

First try a charger marked 2 A or more and the shortest cable you have.

If that is not enough, give the pump its own power: a holder with three or four AA cells. Take the wire out of connector A that goes to the relay's COM screw, and put the holder's red wire under COM instead. The holder's black wire goes into a free hole of connector B, or into a bigger connector together with the three wires there.

We have not tried either way on a real board. Tell us in an issue what worked for you.

## Why it waits and checks

Water needs time to spread through soil. A sensor 5 cm away sees it after some minutes. So the board waits twenty minutes before it judges a watering, and by default one hour before the next.

If the number rose by 3 points or more, the watering counts as arrived. If not, it is a miss. Three misses in a row mean: the tank is empty, the tube is out, or the sensor is out of the soil. All three are reasons to stop.

After a start the board does not know how long the power was away. It acts as if it had just watered, and waits one full waiting time.

## Make the sensor last

The cut edges of these sensors are bare. People who use them for long paint the edges and the small parts at the top with clear nail varnish, and leave the flat faces as they are. We have not tested how much longer that makes them last.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick plant-water. It shows a pot at 48 % that was watered six hours ago.

## Problems

| What you see | What to do |
| --- | --- |
| plantwater.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| The page says "Stopped. Three waterings did not make the soil wetter" | Fill the jar, look for a kink in the tube, and see that its end is still in the pot. Then press "I looked. Go on", or send go over USB. |
| The page says "Stopped. The board started again twice while the pump ran" | The pump takes more power than the charger gives. Use a charger that says 2 A or more and a short thick cable. If that does not help, give the pump its own batteries: see the notes. |
| It says "No reading from the sensor" | A wire of the sensor is loose, or the sensor has failed. Until the reading is back, the board waters nothing. |
| The soil is dry and it does not water | Read the first line of the page. It waits between two waterings, it waits one waiting time after every start, and it has a most for 24 hours. "Water now" works at once. |
| The number jumps up and down | Push the sensor in firmly so that soil touches it on both sides. Keep its cable away from the pump's wires. |
| The relay clicks but the pump only hums | Air is caught in the pump. Shake it under water. Check that nothing blocks the inlet. |
| It waters too much or too little | Change the seconds first, then "Water when the soil is below". Change one thing at a time and wait a day. |
| The light blinks fast | It has stopped and waits for you. Send status over USB, or open the page, to read why. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The watering rules | Passed | 1,649 checks on a computer: the percentage from a reading, one dry spell, an empty tank, an unplugged sensor, the most for a day, the wait after a start, and 400 pretend pots for a week each, where the pump never breaks its own rules |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: fine, dry, the pump runs, stopped for both reasons, no reading from the sensor, and not set up yet |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On a real board: the pump on the same charger as the board | Open | Not done yet |
| How much water one run of the pump gives | Open | Not done yet |
| A real pot for two weeks | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/plant_water/plant_water.ino](firmware/plant_water/plant_water.ino) | The program for the board |
| [firmware/plant_water/config.h](firmware/plant_water/config.h) | The two pins, and which way round your relay works |
| [firmware/plant_water/water_logic.h](firmware/plant_water/water_logic.h) | The rules: the percentage, when to water, when to stop |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_water.cpp](test/test_water.cpp) | 1,649 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |
| [Capacitive soil moisture sensor](https://www.bdtronics.com/capacitive-soil-moisture-sensor-hygrometer-humidity-meter.html) | Tk 185 | BDTronics, Bangladesh |
| [Relay module, 1 channel, 5 V](https://store.roboticsbd.com/electronics-module/702-1-channel-5v-relay-board-module-robotics-bangladesh.html) | Tk 80 | RoboticsBD, Bangladesh |
| [Mini water pump, 3 V, under water](https://store.roboticsbd.com/robotics-parts/949-submersible-3v-mini-dc-water-pump-with-wire-horizontal-type-robotics-bangladesh.html) | Tk 120 | RoboticsBD, Bangladesh |
| [Lever connector, one piece](https://store.roboticsbd.com/home-automation-robotics-bangladesh/1775-224-wago-221-compatible-electrical-connectors-wire-block-clamp-terminal-robotics-bangladesh.html) | Tk 25 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to pin, 20 pieces](https://store.roboticsbd.com/cables-wire/2640-male-to-female-jumper-wires-20-pcs-20cm-robotics-bangladesh.html) | Tk 55 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to socket, 40 pieces](https://othoba.com/20-pcs-male-to-male-male-to-female-female-to-female-jumper-wire-connection-wire-for-breadboard-20-cm-254mm-40pcs-female-female-robotronicsbd-970583) | Tk 160 | Othoba, Bangladesh |

## Sources

- [DFRobot wiki, capacitive soil moisture sensor](https://wiki.dfrobot.com/Capacitive_Soil_Moisture_Sensor_SKU_SEN0193): How this kind of sensor is read, and how it is set with air and water
- [Arduino core for the ESP32, ADC](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html): Reading a voltage on a pin, and which pins work while Wi-Fi is on
- [ESP-IDF, high resolution timer](https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/system/esp_timer.html): The second clock that switches the pump off
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
