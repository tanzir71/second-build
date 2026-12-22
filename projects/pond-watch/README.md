# Pond Watch

Runs the air pump through the night and warns you before the fish are in trouble.

![An open white box with a small circuit board on a green plate, three cables, a float switch and two temperature probes in green holders.](images/hero.webp)

The picture shows version 0.1, which was soldered. Version 0.2 holds the same parts with screws and levers.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $25 to $54 for the monitor. Pump and battery are extra. Time: one weekend. Version 0.2. No soldering.

## Why

Pond water has the least oxygen just before sunrise. Plants stop making oxygen in the dark, while everything in the pond keeps breathing. This is when fish die, and it is when nobody is watching.

A real oxygen sensor costs about $169 and needs a new membrane every few months. So the basic Pond Watch does not measure oxygen. It does the cheap things that help most: it runs an air pump in the dangerous hours, watches water temperature and level, and tells you when something is wrong. You can add the oxygen sensor later without changing anything else.

## What it does

- Runs the pump from 22:00 to 08:00. You can change the hours on your phone.
- Keeps the pump running if the board breaks, loses its clock or restarts. The pump is wired so that a dead board means pump on.
- Reads water temperature near the top and near the bottom. A big difference is a warning: wind or heavy rain can mix the layers and drop the oxygen fast.
- Warns you with a buzzer about hot water, low water, a low battery or a broken sensor.
- Shows everything on a page on your phone, over its own Wi-Fi. No internet, no account, no app.
- Keeps 60 days of readings as files you can open in a spreadsheet.

## What it cannot do

- Without the oxygen sensor it cannot tell you how much oxygen is in the water. Still look at the fish at dawn. Fish gulping air at the top need help now.
- A small 12 V pump is for tanks and small ponds. By our rough estimate, 60 litres of air a minute supports about 50 kg of fish. For a bigger pond, let this board switch a paddle wheel through a contactor that an electrician fits.
- It does not measure pH or ammonia. Cheap pH probes drift and need regular calibration, so a wrong number is likely. Test strips are more honest.

## Safety

- Keep everything in this guide at 12 V. Mains voltage next to a pond can kill you.
- If you must switch a mains aerator, have an electrician fit a contactor and an earth leakage breaker (RCD).
- Put the 5 A fuse within 15 cm of the battery's plus pole. A short circuit without a fuse can start a fire.

## Parts

### The monitor

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit V1 board, 30 pins, with its pins fitted | 1 | $5 to $9 | A board with an ESP32-WROOM-32 and 30 pins, sold with the pins already on it. It presses into the screw terminal board. Avoid the ESP32-C3 and S2: their pins differ. | A 38 pin board, with the 38 pin screw terminal board. |
| Screw terminal board for the ESP32, 30 pins | 1 | $3 to $4 | The ESP32 presses into it. Every pin gets a screw, so nothing is soldered. | The 38 pin version for a 38 pin board. |
| DS18B20 waterproof temperature probe | 2 | $2 to $6 | Steel tip, three wires, 1 m cable or longer. Most cheap ones are copies. Copies are fine here if both probes agree within 1 degree in the same cup of water. | One probe also works. You lose the layer warning. |
| DS3231 clock module | 1 | $2 to $4 | With a coin cell holder, and sold with its pins on. We power it from 3.3 V so it does not try to charge the coin cell. | No clock: the pump then runs all the time, which is safe but uses more power. |
| 5 V relay module, 1 channel | 1 | $1 to $3 | Look for a small jumper marked H and L, and screw terminals marked NO, COM, NC. | A 2 channel module: leave one side empty. |
| 12 V to 5 V USB converter, the kind sold as a motorcycle phone charger | 1 | $1.50 to $4 | Two wires in, a USB socket out. It makes the 5 V for the board, and there is nothing to set. | An LM2596 step-down module that has screw terminals. Set it to 5.0 V with a multimeter before you connect the board, and wire its output to VIN and GND. |
| Float switch | 1 | $1 to $3 | Two wires, no electronics. Used in water tanks. | A magnet in a small bottle that floats next to a reed switch. |
| Active buzzer module | 1 | $0.50 to $1 | Three pins. "Active" means it makes its own tone. | A buzzer module from another kit. |
| Resistors: 4.7k, 22k, 100k | 1 each | $0.20 to $0.50 | Quarter watt. Their legs are clamped in lever connectors. | Two 10k side by side make 5k, close enough for 4.7k. |
| Waterproof junction box, about 150 x 110 x 70 mm | 1 | $3 to $6 | From an electrical shop. Add three cable glands, size PG7. | A food box with a rubber seal. Bring the cables in from below and seal them with silicone. |
| Lever connectors: 7 with 5 holes, 2 with 3 holes | 9 | $2 to $4 | Small blocks with orange levers. Lift a lever, push the bare wire in, close it, then pull gently. They join every wire in this guide. | Screw terminal strips from an electrical shop. |
| Jumper wires, 20 cm: one pack socket to pin, one pack pin to pin | 2 packs | $0.90 to $2 | A socket goes on a module's pin. A pin goes under a screw or a lever. | Thin solid wire from an old network cable, in place of the pin to pin pack. |
| Wire, 1 mm² or thicker, red and black | 2 m each | $1 to $2 | For the 12 V side: battery, fuse, relay and pump. | Wire from an old extension lead. |
| Short USB cable that fits the board | 1 | $0.50 to $2 | From the converter to the board. It only has to carry power. |  |
| Cable ties and tape | 1 set | $0.50 to $1 | To hold the modules on the plate and to cover the bare legs of the resistors. |  |
| Half inch PVC pipe | 2 m | $1 to $2 | Holds the probes in place. Offcuts are fine. | Bamboo, with the probe tied to it. |

### Pump and power

Many farms already have a battery or a small solar system. Use what you have.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| 12 V air pump with hose and air stones | 1 | $10 to $25 | 30 to 60 litres a minute, under 4 A. | A 12 V bilge pump that throws water in the air also adds oxygen. |
| 12 V battery with a charger or solar panel | 1 | $15 to $35 | A 30 W pump for 10 hours uses 300 Wh. A small motorcycle battery cannot do that alone: plan for a panel, a charger or a bigger battery. | A 12 V 5 A adapter, if your power is steady. Then a power cut stops the pump. |
| Fuse holder with wires and a 5 A fuse, and a 1N4007 diode | 1 | $0.50 to $1.50 | Car parts shops have a holder with two wires on it, and the fuse. |  |

### Oxygen sensor, optional

Worth it when one bad night costs more than the sensor.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| DFRobot dissolved oxygen kit, SEN0237-A | 1 | $169 to $185 | You also need its filling liquid: 0.5 mol/L sodium hydroxide. It burns skin and eyes. Wear gloves and glasses. | Borrow a hand meter from the fisheries office and note the readings at dawn. |

Tools: Small screwdriver, knife or wire stripper, drill, computer with a USB cable that carries data, multimeter: useful, not needed.

## Wiring

### ESP32 on its screw terminal board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 4 | Temperature probes, both: Data (yellow) | yellow | through block DATA, with one leg of the 4.7k resistor |
| 3V3 | Temperature probes, both: Plus (red) | red | through block 3V3 A, with the other leg of the 4.7k |
| GND | Temperature probes, both: Minus (black) | black | through block GND A |
| GPIO 21 | Clock DS3231: SDA | blue |  |
| GPIO 22 | Clock DS3231: SCL | green |  |
| 3V3 | Clock DS3231: VCC | red | from block 3V3 B. Not 5 V |
| GND | Clock DS3231: GND | black | from block GND A |
| GPIO 26 | Relay module: IN | orange | jumper on H |
| VIN 5 V | Relay module: VCC | red |  |
| GND | Relay module: GND | black | from block GND B |
| GPIO 27 | Float switch: either wire | white | straight under the screw |
| GND | Float switch: other wire | black | in block GND B |
| GPIO 25 | Buzzer module: I/O or S | purple |  |
| 3V3 | Buzzer module: VCC | red | from block 3V3 B |
| GND | Buzzer module: GND | black | from block GND A |
| GPIO 34 | Oxygen board, optional: Signal | yellow |  |
| 3V3 | Oxygen board, optional: VCC | red | from block 3V3 B |
| GND | Oxygen board, optional: GND | black | from block GND B |

### 12 V battery

| From | To | Wire | Note |
| --- | --- | --- | --- |
| Plus, after fuse | USB converter: red wire | red | in block PLUS |
| Minus | USB converter: black wire | black | in block MINUS |
| USB socket | USB converter: the board's USB socket | black | the short USB cable |
| Plus, after fuse | Relay to pump: Relay COM | red | from block PLUS |
| Relay NC | Relay to pump: Pump + | red | through block PUMP. NC, so no power to the relay means pump on |
| Minus | Relay to pump: Pump - | black | in block MINUS |
| Pump + | Relay to pump: Diode, leg with the stripe | white | in block PUMP. The other leg goes in block MINUS |
| Plus, after fuse | Battery reading: 100k to GPIO 35 | white | 100k from block PLUS to block SENSE |
| Minus | Battery reading: 22k to GPIO 35 | white | 22k from block SENSE to block GND B |
| Minus | Ground link: GND | black | one wire from block MINUS to block GND B |

## Build

### 1. Put the program on the board

About 40 minutes.

1. Install the Arduino IDE. In Boards Manager add "esp32 by Espressif". In Library Manager add "OneWire" and "DallasTemperature".
2. Open firmware/pond_watch/pond_watch.ino.
3. In the Tools menu pick the board "ESP32 Dev Module" and the partition scheme "No OTA (2MB APP/2MB SPIFFS)".
4. Connect the board by USB and press Upload. If it says "Connecting..." and stops, hold the BOOT button while it tries.
5. Open the Serial Monitor at 115200. Press the EN button on the board. Write the Wi-Fi key it prints on a piece of tape. You will stick it on the box.

**Check:** Your phone sees a Wi-Fi network called PondWatch.

No port in the menu: try another USB cable. Many cables only charge.

### 2. Check the 5 V converter

About 5 minutes.

1. Connect only the battery, the fuse and the USB converter. Its red wire goes to plus, after the fuse. Its black wire goes to minus.
2. Plug a phone into its USB socket.

**Check:** The phone charges.

Over 5.5 V will destroy the board. Do not go on until this is right.

### 3. Wire the sensors

About 60 minutes.

1. Take the battery off. Power the board by USB from the computer for now.
2. Press the ESP32 into the screw terminal board. Nothing is soldered: a socket goes on a module's pin, and a bare end or a pin goes under a screw or into a lever block. Pull each wire gently after you close it.
3. Block DATA: the yellow wires of both probes, one leg of the 4.7k resistor and a wire to the screw of GPIO 4.
4. Block 3V3 A: the red wires of both probes, the other leg of the 4.7k resistor, a wire to the 3V3 screw and a short wire to block 3V3 B. Block 3V3 B then feeds VCC of the clock and of the buzzer.
5. Block GND A: a wire to a GND screw, the black wires of both probes, and GND of the clock and of the buzzer. Block GND B: a wire to the other GND screw, GND of the relay and one wire of the float switch. Leave its other holes free.
6. The other wires go straight to their screws, as in the table. Do one module, test it, then do the next.
7. Open 192.168.4.1 on your phone while it is on the PondWatch Wi-Fi. Enter the key when it asks. The page sets the clock from your phone.

**Check:** The page shows two temperatures and the right time.

No temperature: check the 4.7k resistor first.

### 4. Tell it which probe is the top one

About 5 minutes.

1. Hold one probe in your hand for one minute. This will be the top probe.
2. In the Serial Monitor type: top
3. Mark that cable with tape.

**Check:** On the page, "Water near the top" goes up when you warm that probe.

### 5. Wire the relay and the pump

About 40 minutes.

1. Set the relay module's jumper to H.
2. Block PLUS: the wire from the fuse, a wire to the relay's COM, the red wire of the USB converter and one leg of the 100k resistor. Use thick wire for the pump, 1 mm² or more.
3. Block PUMP: a wire from the relay's NC, the pump's plus wire and the diode's leg with the stripe.
4. Block MINUS: battery minus, the pump's minus wire, the black wire of the converter, the diode's other leg and a wire to block GND B.
5. Block SENSE: the other leg of the 100k resistor, one leg of the 22k resistor and a wire to the screw of GPIO 35. The other leg of the 22k goes into block GND B.
6. Wrap the bare legs of the resistors and the diode with tape. Unplug the computer's cable, then plug the short USB cable from the converter into the board.

**Check:** With the board running, press "Off, 2 hours" on the page: the pump stops. Press "Automatic": it goes back to its hours.

Pump does the opposite: you used NO instead of NC, or the jumper is on L.

### 6. Test that a dead board keeps the pump on

About 5 minutes.

1. Turn the pump off from the page.
2. Pull the USB cable out of the board, so the board loses power.

**Check:** The pump starts by itself. This is the most important test in this guide.

Pump stays off: move the pump wire from NO to NC. Do not use the box at the pond until this works.

### 7. Put it in the box

About 60 minutes.

1. Print mount_plate.stl, or cut plywood of 130 x 90 mm and drill holes for cable ties.
2. Tie the modules to the plate. Keep the 12 V wires on one side and the sensor wires on the other.
3. Bring every cable in from below through a gland, with a loop hanging lower than the box so water drips off.
4. Stick the Wi-Fi key inside the lid. Close the lid with its rubber seal.

![The same box taken apart: lid, circuit boards, green mounting plate, box, cables and probes.](images/exploded.webp)

**Check:** Spray the closed box with water for a minute, open it, and find it dry.

### 8. Put the probes in the pond

About 45 minutes.

1. Print two probe holders, or drill bottle caps that fit the pipe. Push the probes in.
2. Fix one pipe so its probe is 20 cm under the surface. Fix the other so its probe is 20 cm above the mud.
3. Fix the float switch at the lowest level you accept. If it warns when the water is high, turn it upside down.
4. Hang the box on a post in the shade, above the highest flood you remember.

**Check:** Leave it for one night. In the morning the page shows a line for the night and the pump was on before sunrise.

### 9. Optional: alerts on your phone from far away

About 15 minutes.

1. This needs Wi-Fi with internet at the pond. Everything else works without it.
2. Install the free ntfy app. Make up a long topic name that nobody can guess, like pond-k3m9x2qa7, and subscribe to it.
3. Type the same name in "Phone alert address" on the Pond Watch page, with your home Wi-Fi name and password.

**Check:** Pull out both temperature probes. After about 30 seconds your phone gets a message.

Anyone who knows the topic name can read the alerts. That is why it has to be long.

### 10. Optional: add the oxygen sensor

About 60 minutes.

1. Fill the probe's cap with the 0.5 mol/L sodium hydroxide, with gloves and glasses on. Wait for a stable reading, up to a day the first time.
2. Blow air through a bucket of clean water for 20 minutes with an air stone. Hang the oxygen probe and a temperature probe in it and stir.
3. In the Serial Monitor type: oxygen
4. On the page set "Oxygen probe fitted" to 1.
5. Change the liquid every month. Change the membrane cap every 1 to 2 months in muddy water.

**Check:** In the bucket the page shows about 8 mg/L at 27 °C. Now the pump also starts when oxygen falls below 4 mg/L.

The probe can add pump hours, but it can never cancel the hours from 03:00 to 07:00. A dirty probe should not be able to kill your fish.

## Problems

| What you see | What to do |
| --- | --- |
| The board restarts when the pump starts | The battery voltage drops. Use thicker wire to the pump, and connect the USB converter directly to the battery, not to the pump wires. |
| Temperature shows "No reading" | Check the 4.7k resistor, then the probe's red wire. If only one of two probes shows, try each one alone. |
| A temperature is wrong by more than 1 degree | Put both probes in a cup of melting ice. Both should show close to 0. Replace the one that does not. Many cheap probes are copies. |
| The clock is wrong after a power cut | The coin cell is empty. Until you change it, the pump stays on all the time. |
| The relay clicks, but the pump does not run | Check the fuse. Then measure 12 V between NC and battery minus. |
| The relay never switches off | Your module needs a low signal. Change RELAY_ACTIVE to LOW in config.h and upload again. Then repeat the dead board test. |
| A reading comes and goes | A wire is loose. Open the lever or the screw, push the wire in further and close it again. A resistor leg has to go in deep enough for the lever to grip it. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Pump rules | Passed | 35 checks on a computer: night hours, low oxygen, broken probe, lost clock, a hand setting that runs out |
| Firmware | Passed | Compiles for the ESP32 with Arduino core 3.3.13 |
| Printed parts | Passed | Both 3D files are closed solids |
| On a bench with real parts | Open | Not done yet |
| One month at a real pond | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/pond_watch/pond_watch.ino](firmware/pond_watch/pond_watch.ino) | The program |
| [firmware/pond_watch/config.h](firmware/pond_watch/config.h) | Pins and wiring choices |
| [firmware/pond_watch/aerator_logic.h](firmware/pond_watch/aerator_logic.h) | When the pump runs |
| [firmware/pond_watch/clock.h](firmware/pond_watch/clock.h) | Reads the clock module |
| [firmware/pond_watch/page.h](firmware/pond_watch/page.h) | The phone page |
| [test/test_aerator.cpp](test/test_aerator.cpp) | Tests for the pump rules |
| [cad/mount_plate.scad](cad/mount_plate.scad) | Plate, OpenSCAD source |
| [cad/mount_plate.stl](cad/mount_plate.stl) | Plate, ready to print |
| [cad/probe_holder.scad](cad/probe_holder.scad) | Probe holder, OpenSCAD source |
| [cad/probe_holder.stl](cad/probe_holder.stl) | Probe holder, ready to print, two needed |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit V1](https://techshopbd.com/product/esp32-development-board-devkit-v1-usb-type-c) | Tk 680 | TechShopBD, Bangladesh |
| [ESP32 38 pin board](https://probots.co.in/esp32-wroom-32-nodemcu-38-pin-micro-usb-development-board.html) | ₹499 | Probots, India |
| [DS18B20 probe](https://www.bdtronics.com/ds18b20-waterproof-digital-temperature-sensor-probe-with-1-meter-cable.html) | Tk 330 | BDTronics, Bangladesh |
| [DS18B20 probe](https://probots.co.in/ds18b20-waterproof-temperature-sensor-for-arduino-raspberry.html) | ₹89 | Probots, India |
| [DS18B20 probe](https://store.nerokas.co.ke/index.php) | KSh 600 | Nerokas, Kenya |
| [DS3231 clock](https://techshopbd.com/product/rtc-eeprom-module-ds3231) | Tk 320 | TechShopBD, Bangladesh |
| [2 channel relay](https://techshopbd.com/product/2-channel-5v-relay-module) | Tk 250 | TechShopBD, Bangladesh |
| [Screw terminal board for ESP32, 30 pins](https://store.roboticsbd.com/development-boards/3260-esp32-s-screw-terminal-adapter-robotics-bangladesh.html) | Tk 395 | RoboticsBD, Bangladesh |
| [Lever connector](https://store.roboticsbd.com/home-automation-robotics-bangladesh/1775-224-wago-221-compatible-electrical-connectors-wire-block-clamp-terminal-robotics-bangladesh.html) | Tk 25 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to pin, 20 pieces](https://store.roboticsbd.com/cables-wire/2640-male-to-female-jumper-wires-20-pcs-20cm-robotics-bangladesh.html) | Tk 55 | RoboticsBD, Bangladesh |

## Sources

- [University of Florida IFAS, Dissolved Oxygen for Fish Production (FA002)](https://ask.ifas.ufl.edu/publication/fa002): Oxygen levels that harm fish, lowest oxygen before daybreak, night timer hours, layers and storms
- [FAO, Nile tilapia fact sheet](https://www.fao.org/fishery/docs/CDrom/aquaculture/I1129m/file/en/en_niletilapia.htm): Temperature limits for tilapia
- [DFRobot, SEN0237-A manual and sample code](https://wiki.dfrobot.com/sen0237-a/): Membrane and liquid changes, calibration, 35 mV per degree correction
- [DFRobot, SEN0237-A product page, $169.00](https://www.dfrobot.com/product-1628.html): Price of the oxygen kit
- [USGS, DOTABLES oxygen solubility](https://water.usgs.gov/software/DOTABLES): How much oxygen water can hold
- [Bórquez López and others, Sensors 20(21) 6112, 2020](https://pmc.ncbi.nlm.nih.gov/articles/PMC7662340): Accuracy of low-cost probes against lab instruments, tested in small tanks
- [A Low-Cost pH Sensor for Real-Time Monitoring of Aquaculture Systems, Sensors, 2025](https://pmc.ncbi.nlm.nih.gov/articles/PMC12074378/): Why ordinary pH probes drift and need regular calibration
- [CNX Software on Chris Petrich's DS18B20 study](https://www.cnx-software.com/2020/07/13/fake-ds18b20-temperature-sensors-counterfeit-clones/): Why most cheap probes are copies and what goes wrong
- [Arduino Forum, DS3231 modules and coin cells](https://forum.arduino.cc/t/ds3231-cr2032-vs-lir2032-warning-is-your-module-killing-the-battery/557346): The charging problem we avoid by using 3.3 V
- [The Financial Express, BTRC prepares 2G sunset plan by 2029](https://thefinancialexpress.com.bd/trade/btrc-prepares-2g-sunset-plan-by-2029): Why there is no SIM800 text message module: 2G is closing

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
