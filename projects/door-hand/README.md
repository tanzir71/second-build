# Door Hand

Slides the bolt you already have on the inside of your door, from a button or from your phone. Your hand still works it.

![A sliding bolt on a wooden door. A flat green link lies over the bolt's knob with a prong on each side. The link runs back to a green arm under a green plate, which holds a black servo on four white pipe legs.](images/hero.webp)

Drawn from the part files, not a photo. Green parts are the ones you make.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $31 to $67 for all parts, printed at home or cut by hand. Time: two evenings. Version 0.2. No soldering.

## Why

In Bangladesh most rooms, and many front doors, are shut from inside with a sliding bolt: the chitkini (ছিটকিনি). It costs Tk 80 to 170 and it works. Door Hand keeps that bolt and adds a small motor that slides it when your hands are full, when you are already in bed, or for someone who cannot reach it.

The motor never holds on to the bolt. A flat link with two prongs lies over the knob with a wide gap. The motor pushes the knob to its end, then goes back to the middle, where it touches nothing. So a hand can always slide the bolt, also when the power is out or the motor is broken. One finger lifts the link off the knob.

Every wire is clamped or screwed. There is no soldering.

## What it does

- Locks and unlocks from a bell push inside, or from your phone on the home Wi-Fi.
- Checks that the door is shut before it locks, and checks with a sensor that the bolt really moved.
- Can lock from far away and tell you if the door is locked. Unlocking from far away is off until you switch it on.
- Gives every phone its own key. Up to 4 phones. You can remove one without changing the others.
- Signs every message. The message server in between cannot open your door, repeat an old command or read what you sent.
- Draws its own three parts for your bolt: you give a script two measurements.

## What it cannot do

- It fits one kind of bolt: a sliding bolt with a knob, fitted sideways on the room side of a wooden door, that slides 25 to 45 mm. It does not fit bolts that slide up or down, a hasbolt with a hanging handle, or a padlock.
- The knob has to stay pointing straight out. On a barrel bolt this means filling its two notches. After that only friction holds the bolt at each end.
- It needs a bolt that slides with one finger. It will not pull a sagging door into line.
- The plate with the servo stands about 8 cm off the door and sits a hand's width behind the knob.
- It does not make the door stronger. Reported break-ins in Dhaka go through cut window grills, and this does nothing against that.
- A phone that can lock the door is a key. If you lose the phone, remove its key the same day.
- Nobody has measured how hard real bolts are to slide. The force numbers here come from the servo makers' figures.

## Safety

- People must be able to get out in a fire, in the dark, without a phone. Slide the bolt by hand with the power off before you use it. Show everyone at home how to lift the link off the knob.
- An inside bolt has no keyhole outside. Never lock it with the motor when nobody stays inside. If the board, the Wi-Fi or the power fails, you cannot get back in. Lock an empty home with its outside lock, as before.
- Never fit it to a bolt on the outside of a door, or on a door that other people need as their way out.
- It never locks by itself after a time, and it has no child lock. Do not add them.
- Keep fingers away from the arm under the plate while it moves. It can push with about 5 kg.
- If you rent, or the building is shared, ask first. Fire rules say a way out must open from inside without a key or a tool.

## Parts

### Everything you need

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins, with its pins fitted | 1 | $4 to $7 | Ask the shop if the pins are already soldered on. Count the pins: the screw board has to match. | A 38 pin board with a 38 pin screw board. |
| Screw terminal board for the ESP32, 30 pins | 1 | $3 to $4 | The ESP32 presses into it. Every pin gets a screw, so nothing is soldered. | The 38 pin version for a 38 pin board. |
| Servo, 20 kg, standard size, metal gears (TD-8120MG or DS3218) | 1 | $12 to $24 | Standard size is 40 x 20 mm. 180 or 270 degrees both work. A round metal horn makes it easier to fit the arm. | DS3225 or RDS3218, same size.<br>An MG996R only for a bolt that slides with no effort: it has half the push. |
| 5 V 3 A adapter with a fixed cable | 1 | $3 to $6 | You cut the plug off and clamp the two wires. A weak adapter makes the board restart when the motor starts. | A 5 V 3 A phone charger and an old USB cable to cut. |
| Door alarm sensor with wires (magnetic contact) | 2 | $3 to $4 | Each has two halves: one with wires, one with a magnet. Buy the kind that closes when the magnet is near. One pair watches the door, one watches the bolt. | Any reed sensor with two wires and its magnet. |
| Lever connectors with 5 holes | 2 | $0.50 to $2 | They clamp wires without tools. One joins all the plus wires, one all the minus wires. | Four with 3 holes, joined in pairs by a short wire.<br>A screw terminal strip from an electrical shop. |
| Jumper wires, one pack pin to pin and one pack pin to socket | 2 packs | $0.90 to $2.50 | Three pin to pin wires go into the servo's plug. Three pin to socket wires go on the buzzer. | Thin solid wire from an old network cable, for the servo plug. |
| Bell push with two screws | 1 | $0.50 to $2 | An ordinary doorbell button from an electrical shop. | Any push button with screw terminals. |
| Active buzzer module, 3 pins | 1 | $0.40 to $1 | It beeps when it gets power, with no program needed for the tone. | A buzzer module from another kit. |
| Capacitor, 1000 µF, 10 V or more | 1 | $0.10 to $0.50 | Evens out the power when the motor starts. Its two legs go into the lever connectors. | Two of 470 µF side by side. |
| The three flat parts: link, arm and plate | about 60 g of print, or one 5 mm board | $1 to $6 | Print them lying flat. Or print the paper drawings at full size and cut the parts from a 5 mm plastic cutting board. | 5 mm plywood for the plate, 3 mm aluminium flat bar for the link and the arm. |
| Hardware: 4 wood screws 4 x 70 mm, 20 cm of half inch PVC pipe, 1 bolt M4 x 20 with 2 nuts and 3 washers, 2 screws M3 x 10 | 1 set | $1.50 to $3 | Any hardware shop. Measure your door first: the wood screws must not come out the other side. | Wooden blocks in place of the pipe legs. |
| Cable ties, double sided foam tape, epoxy putty | a little of each | $0.50 to $2 | Ties hold the bolt sensor's magnet under the knob. Putty fills the two notches of a barrel bolt. | Hot glue in place of the putty. |
| Small plastic box for the board | 1 | $1 to $3 | About 120 x 80 x 40 mm. It hides the board, the connectors and the buzzer. | A soap box or an electrical junction box. |

### Optional: power cuts

Keeps the motor working in a power cut. The bolt works by hand without it.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| Mini UPS for a router, with a 5 V output | 1 | $5 to $14 | It has to give 5 V at 2 A or more. Not tested with this servo yet. | A power bank that can charge and give power at the same time. |

Tools: Screwdrivers, small and medium, drill with a 3 mm bit, hacksaw, for the pipe, ruler or calliper, and a kitchen scale, knife or wire stripper, multimeter, to find plus on the adapter, computer with a USB cable that carries data, 3D printer or a print shop. Or a fine saw and a file.

## Wiring

### ESP32 on its screw board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 18 | Servo plug: Signal (orange or yellow) | orange | pin to pin jumper |
| GPIO 32 | Bolt sensor: either wire | white | closed when the bolt is locked |
| GND | Bolt sensor: other wire | black |  |
| GPIO 33 | Door sensor: either wire | white | closed when the door is shut |
| GND | Door sensor: other wire | black |  |
| GPIO 25 | Bell push: one screw | blue |  |
| GND | Bell push: other screw | black |  |
| GPIO 26 | Buzzer module: I/O or S | purple | pin to socket jumper |
| 3V3 | Buzzer module: VCC | red |  |
| GND | Buzzer module: GND | black |  |

### 5 V 3 A adapter, through the two lever connectors

| From | To | Wire | Note |
| --- | --- | --- | --- |
| Plus | ESP32 screw board: VIN or 5V | red |  |
| Minus | ESP32 screw board: GND | black |  |
| Plus | Servo plug: middle wire (red) | red | pin to pin jumper |
| Minus | Servo plug: brown or black wire | black | pin to pin jumper |
| Plus | Capacitor, 1000 µF: long leg | red |  |
| Minus | Capacitor, 1000 µF: short leg, by the stripe | black |  |

## Build

### 1. Look at your bolt

About 20 minutes.

1. Door Hand fits a sliding bolt with a small knob, fitted sideways on the room side of the door. Check that yours is this kind.
2. Shut the door and slide the bolt with one finger. If you have to push or lift the door first, fix the door: the motor is about as strong as one finger.
3. Hold a kitchen scale on its side and push the knob with its plate. Read the scale at the moment the bolt moves.
4. Measure three things: how far the knob slides, how thick the knob is where a finger pushes it, and how far its tip stands out from the door.
5. Look for free, flat door behind the knob, on the side away from the frame: 17 cm long, starting 8 cm from the knob, reaching 7 cm above the bolt's line and 5 cm below it.

**Check:** The bolt moves before the scale shows 2 kg, in both directions.

Too stiff: oil it, and move the socket on the frame until the bolt enters without rubbing. A stiff bolt stalls the motor.

### 2. Stop the knob from dropping

About 15 minutes.

1. Slide the bolt to each end and let go. On many bolts the knob then drops sideways into a notch. The notch is for hands. The motor can slide the knob but cannot turn it.
2. If your knob drops: knead a pea of epoxy putty and press it into each notch, level with the slot. Wipe off what stands out. Let it set for the time on the pack.
3. If your bolt has no notches, or the knob stays straight by itself, skip this step.

**Check:** The knob points straight out from the door over its whole travel, and still slides with one finger.

The knob rubs on the putty: scrape it level with a knife before it is fully hard.

### 3. Make the three flat parts

About 240 minutes.

1. The files in the cad folder fit a bolt that slides 30 mm and has a 10 mm knob. For other sizes run: python make_parts.py --travel 35 --knob 12. It writes new files and prints where the servo has to sit.
2. To print: lay each part flat. PETG or PLA, 4 walls, 40 % infill.
3. To cut by hand: print the three .svg drawings on paper at 100 %. Check the 50 mm line with a ruler. Glue the paper on a 5 mm plastic cutting board. Drill the holes first, then saw and file to the line.
4. Saw four pieces of the PVC pipe, all the same length: how far your knob stands out, plus 12 mm.

![The parts pulled apart, from the door outward: the bolt with its knob, the green link, the green arm, four white pipe legs, the green plate and the black servo.](images/exploded.webp)

**Check:** The M4 bolt turns freely in the hole of the link and of the arm. The servo's body drops into the window in the plate.

A hole is tight: open it with the drill. The window is tight: file it.

### 4. Put the program on the board

About 30 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/door_hand/door_hand.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

**Check:** It prints a lock id and says the angles are NOT SAVED.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 5. Wire it on the table

About 45 minutes.

1. Unplug the USB cable. Press the ESP32 into its screw board. The pin names printed on both have to match.
2. Cut the plug off the adapter's cable. Pull the two wires apart for 5 cm and strip 10 mm of each. Keep the bare ends apart.
3. Plug the adapter in for a moment and measure the two wires with the multimeter. When it shows +5, the wire on the red probe is plus. Mark it with tape. Unplug.
4. Clamp the wires into the two lever connectors as in the drawing: one connector for plus, one for minus. The capacitor's long leg goes to plus.
5. Push three pin to pin jumpers into the servo's plug. The middle one goes to plus, brown or black to minus, orange or yellow to GPIO 18.
6. Screw in the bell push, the buzzer and the two sensors as in the drawing. Do not fit the arm on the servo yet.

**Check:** Plug in the adapter and the USB cable. Type: go 100, then: go 170. The servo turns both ways and the board does not restart.

The board restarts: the adapter is too weak, or a wire is loose in a connector. Nothing moves: plus and minus are swapped at the servo plug.

### 6. Fit the servo, the arm and the link

About 25 minutes.

1. Put the servo's body through the window in the plate until its ears rest on the plate. Fix it with its four screws.
2. Type: go 135. This is the middle, and the resting place.
3. Screw the arm on the servo's horn so that it points across the servo, at the middle of the plate's long empty half.
4. Push the M4 bolt through the arm from the servo's side. Add a washer, the link, a washer and the two nuts. Lock the nuts against each other so the link still swings freely.

**Check:** Type go 64, then go 206, then go 135. The arm swings the same amount to each side.

The arm is not straight at 135: take it off the horn, turn it one tooth and try again.

### 7. Fit it on the door

About 40 minutes.

1. Slide the bolt to the middle of its travel. For the files as they are, mark a point on the door 110 mm from the middle of the knob, on the side away from the frame, and 24 mm above the bolt's centre line. If you ran the script, use the two numbers it printed.
2. Hold the plate with the servo's shaft over the mark and the plate's long side upright. Mark the four corner holes. Drill 3 mm holes, 15 mm deep. Do not drill through the door.
3. Put a pipe piece under each corner and drive the four long screws through the plate and the pipes into the door.
4. Lay the link over the knob, so its bar rests on top of the knob and one prong hangs on each side.

![A sliding bolt on a wooden door. A flat green link lies over the bolt's knob with a prong on each side. The link runs back to a green arm under a green plate, which holds a black servo on four white pipe legs.](images/hero.webp)

**Check:** With the arm at rest, slide the bolt by hand from end to end. The knob never touches a prong: there are about 3 mm of air at each end. Lift the link off the knob with one finger and let it drop back.

The knob touches a prong at one end: the plate sits too far to that side. Move it, or rest the arm a few degrees away from 135. The link does not lie level: add or take away washers on the M4 bolt.

### 8. Fit the two sensors

About 30 minutes.

1. Door sensor: stick the half with wires on the door near its edge, and the magnet half on the frame, so they face each other when the door is shut.
2. Bolt sensor: tie its magnet half under the knob with two cable ties, below the link.
3. Lock the bolt by hand. Hold the half with wires on the door just below the bolt, under the magnet. Type status. Move it until it says "bolt switch: locked", and stick it there.
4. Lead the wires to the box with tape, away from the arm.

**Check:** Slide the bolt by hand and open and close the door. Every time, status shows the truth.

It always says locked: move the wired half a little further from the magnet. It never says locked: move it closer. On some steel bolts this may not work well. Please tell us what you find.

### 9. Teach it the two ends

About 20 minutes.

1. Keep the door open, so nobody gets locked in. Hold the door sensor's magnet against its other half, so the lock thinks the door is shut.
2. Type go 145, go 155 and so on, in steps of 10, until the bolt reaches its end. Note the first number at which it is fully out. Go back with: go 135.
3. Do the same downward from 135 for the other direction.
4. Type lock and the first number, unlock and the second number, rest 135, then: save. With a 270 degree servo the numbers are close to 206 and 64. With a 180 degree servo they are further from 135, near 240 and 30.

**Check:** Type lock, then unlock. Each time the bolt slides fully, the arm goes back to the middle and you hear one short beep.

Five long beeps mean stuck: the bolt did not reach its end, or the bolt sensor did not see it. The servo hums at the end: the number is too far. Go back by 5.

### 10. Do the safety test

About 10 minutes.

1. Lock the door from inside with the bell push. Pull the adapter out of the wall.
2. Slide the bolt open by hand. Do it again with your eyes closed.
3. Now the worst case. Plug in, type go 180 so that a prong rests against the knob, and pull the plug again. Lift the link off the knob with one finger and slide the bolt.
4. Let everyone who lives there do both.

**Check:** Every person opens the bolt in a few seconds, in the dark, without help.

Do not use Door Hand on this door until this works.

### 11. Add your phone, at home

About 15 minutes.

1. Type wifi and enter your home Wi-Fi name and password. Type restart.
2. Type addkey and a name, like: addkey Rina. It prints a phone code that starts with DH1.
3. On the phone open http://doorhand.local, or the address that status shows. Paste the code and press Save.
4. Then delete the message or note you used to send yourself the code.

**Check:** Check, Lock and Unlock work from the phone while it is on your home Wi-Fi.

The page does not open: use the number address from status. Some phones do not know .local names.

### 12. Optional: lock it from away

About 45 minutes.

1. You need a message server (MQTT) with a password and encryption. You can run Mosquitto on your own server, or use a hosted one with a free plan.
2. Type server and answer its questions. Type restart. Remove the old key and make a new one with addkey: the new phone code holds the server address too.
3. Put the two files from the remote folder on any https website you have. Open the page on the phone and paste the new code. The page holds no secrets, only the phone does.
4. From away you can now lock and check. Unlocking from away stays off. To allow it, type: away on. Think first: after that, a lost phone can open the bolt from anywhere.

**Check:** Turn off the phone's Wi-Fi. Press Check on mobile data. It answers in a few seconds.

"The lock is not online": the lock lost its Wi-Fi, or the server name is wrong. The Serial Monitor shows "message server: connected" when it is right.

## Prices and what is not known

The prices were read on the shops' pages on 23 December 2026, at Tk 124.70 for one US dollar. They change.

The adapter in the list is sold for the Raspberry Pi 4. Nobody here has checked its cable. Any 5 V 3 A adapter with a fixed cable will do.

Shop pages do not say if a board's pins are soldered on. Ask before you buy.

## Problems

| What you see | What to do |
| --- | --- |
| Five long beeps | The bolt did not slide fully, or the bolt sensor did not see it. Slide it by hand. If it is stiff, oil it and line up the socket on the frame. If it moved fully, check the sensor with status. |
| Three quick beeps | The door is open, so it will not lock. If the door is shut, check the door sensor. |
| The board restarts when the arm moves | Use a 3 A adapter. Push every wire fully into its lever connector. Check that the capacitor's long leg is on plus. |
| The servo hums at rest | A prong is touching the knob. Change the rest angle by a few degrees until the knob is free at both ends. |
| The link slips off the knob | The link's bar has to lie on top of the knob. Add washers on the M4 bolt until the link is level, and check that the knob still points straight out. |
| The bolt creeps open when the door is slammed | With the notches filled, only friction holds the bolt. Version 0.2 has no catch for this yet. Do not fill the notches on a door that is slammed often, and do not use Door Hand there. |
| "Not unlocked" on the phone when you are away | Unlocking from away is off. That is the safe setting. To change it, connect the USB cable and type: away on. |
| "The lock did not accept this key" | The key was removed, or the phone code is from before you typed server. Make a new one with addkey. |
| A phone is lost | Connect the USB cable, type status to see the numbers, then removekey and the number. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Link, arm and plate | Passed | A script moved the drawn parts through lock and unlock for 15 bolt sizes. The bolt reached both ends, the knob stayed free at rest, and nothing came within 3 mm of the legs |
| Swing and push | Passed | 18 checks of the arm's angles and force. A 20 kg servo gives 26 N at half its stall torque, on a 30 mm bolt |
| Remote link, lock side | Passed | 26 checks: wrong key, old command sent again, changed message, late message, 200,000 random messages. None opened the lock |
| Remote link, phone side | Passed | The phone page's code locked and unlocked a simulated lock. An earlier run also went through a real Mosquitto server; that part was not repeated for 0.2 |
| Firmware | Passed | Compiles for the ESP32 with Arduino core 2.0.17. The few lines that differ for core 3 are the ones from version 0.1 and were not compiled again |
| On a real door | Open | Not done yet |
| How hard real bolts are to slide | Open | Not done yet |
| Bolt sensor on a steel bolt | Open | Not done yet |
| Review by a security specialist | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/door_hand/door_hand.ino](firmware/door_hand/door_hand.ino) | The program |
| [firmware/door_hand/config.h](firmware/door_hand/config.h) | Pins and servo pulses |
| [firmware/door_hand/bolt_logic.h](firmware/door_hand/bolt_logic.h) | How far the arm swings, and how hard it pushes |
| [firmware/door_hand/lock_protocol.h](firmware/door_hand/lock_protocol.h) | The signed messages, with an explanation |
| [firmware/door_hand/page.h](firmware/door_hand/page.h) | The phone page, packed into the program |
| [remote/index.html](remote/index.html) | The phone page |
| [remote/doorhand.js](remote/doorhand.js) | The phone's side of the signed messages |
| [cad/make_parts.py](cad/make_parts.py) | Draws the three parts for your bolt |
| [cad/link.stl](cad/link.stl) | Link for a 30 mm bolt with a 10 mm knob, to print |
| [cad/link.svg](cad/link.svg) | The same link as a drawing to cut by hand |
| [cad/crank_arm.stl](cad/crank_arm.stl) | Arm, to print |
| [cad/crank_arm.svg](cad/crank_arm.svg) | Arm, to cut by hand |
| [cad/bridge_plate.stl](cad/bridge_plate.stl) | Plate, to print |
| [cad/bridge_plate.svg](cad/bridge_plate.svg) | Plate, to cut by hand |
| [test/check_linkage.py](test/check_linkage.py) | Moves the drawn parts through lock and unlock |
| [test/test_bolt.cpp](test/test_bolt.cpp) | Arm angles and push |
| [test/test_protocol.cpp](test/test_protocol.cpp) | Attacks on the link that have to fail |
| [test/test_remote.mjs](test/test_remote.mjs) | Phone page against a simulated lock |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [Tower bolt, 6 inch, stainless](https://othoba.com/tower-bolt-6-inch) | Tk 80 | Othoba, Bangladesh |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |
| [Screw terminal board for ESP32, 30 pins](https://store.roboticsbd.com/development-boards/3260-esp32-s-screw-terminal-adapter-robotics-bangladesh.html) | Tk 395 | RoboticsBD, Bangladesh |
| [TD-8120MG servo, 20 kg, 180 degrees](https://store.roboticsbd.com/motor/3227-td-8120mg-digital-high-torque-servo-motor-metal-gear-20kg-180-robotics-bangladesh.html) | Tk 1,495 | RoboticsBD, Bangladesh |
| [DS3218 servo, 20 kg, 270 degrees](https://store.roboticsbd.com/motor/2674-dsservo-ds3218-20kg-digital-metal-servo-with-metal-servo-horn-270-degree-robotics-bangladesh.html) | Tk 2,990 | RoboticsBD, Bangladesh |
| [Magnetic door sensor with wires](https://store.roboticsbd.com/sensors/2848-magnetic-sensor-doorwindow-reed-switch-robotics-bangladesh.html) | Tk 180 | RoboticsBD, Bangladesh |
| [Lever connector](https://store.roboticsbd.com/home-automation-robotics-bangladesh/1775-224-wago-221-compatible-electrical-connectors-wire-block-clamp-terminal-robotics-bangladesh.html) | Tk 25 | RoboticsBD, Bangladesh |
| [Jumper wires, 20 pieces](https://store.roboticsbd.com/cables-wire/2640-male-to-female-jumper-wires-20-pcs-20cm-robotics-bangladesh.html) | Tk 55 | RoboticsBD, Bangladesh |
| [Active buzzer module](https://store.roboticsbd.com/audio-voice-piezo-buzzer-speech-module/2301-active-buzzer-module-robotics-bangladesh.html) | Tk 52 | RoboticsBD, Bangladesh |
| [5 V 3 A adapter](https://techshopbd.com/product/raspberry-pi-4-power-adapter-5v-3a) | Tk 550 | TechShopBD, Bangladesh |
| [Mini UPS for a router](https://www.startech.com.bd/mini-ups) | Tk 650 to 1,750 | Star Tech, Bangladesh |

## Sources

- [IS 204 Part 1, tower bolts (Indian standard)](https://law.resource.org/pub/in/bis/S03/is.204.1.1991.pdf): A barrel bolt has a 10 or 12 mm rod and two notches 30 mm apart: that is its travel
- [Othoba, 6 inch tower bolt](https://othoba.com/tower-bolt-6-inch): A bolt sold in Bangladesh: 140 x 36 mm, 8 mm rod, stands 15 mm off the door
- [Bangladesh National Building Code 2006, means of escape (unofficial copy)](https://docs.sayed.app/bnbc2006/part-4-fire-protection/chapter-3-means-of-escape): Exit doors must open from the inside without a key
- [I Dig Hardware, Decoded: deadbolts in a means of egress](https://idighardware.com/2023/06/decoded-deadbolts-in-a-means-of-egress/): Exit doors must open from inside without a key, a tool or special knowledge
- [US Access Board, operable parts](https://www.access-board.gov/ada/guides/chapter-3-operable-parts/): 22 N as the most a hand should need. Our target is 20 to 30 N
- [Engineering ToolBox, friction coefficients](https://engineeringtoolbox.com/friction-coefficients-d_778.html): Steel on steel friction, for the estimate of how hard a bolt slides
- [DS3218 servo specifications](https://manuals.plus/asin/B07FMBBPD2): Stall torque of the 20 kg servo
- [MG996R datasheet](https://courses.ece.cornell.edu/ece5990/ECE5725_Spring2020_Projects/May_15_Demo/Smart%20Lock/W_pp445_yl656/datasheet/MG996R_Tower-Pro.pdf): Stall torque of the smaller servo, which is too weak to count on
- [Hackaday, A simple app controlled door lock](https://hackaday.com/2020/01/16/a-simple-app-controlled-door-lock): An earlier hobby bolt motor that opens for anyone nearby. No code or files were copied
- [Tom's Guide, Bluetooth lock hacks at DEF CON 2016](https://www.tomsguide.com/us/bluetooth-lock-hacks-defcon2016,news-23129.html): 12 of 16 tested locks opened for a nearby attacker: why every message here is signed
- [Help Net Security, unsecured MQTT servers](https://www.helpnetsecurity.com/2018/08/20/unsecured-mqtt-servers): About 32,000 message servers online with no password: why the server is not trusted
- [Prothom Alo, home break-ins in Dhaka](https://www.prothomalo.com/bangladesh/crime/jc28y5d7ku): Reported break-ins go through cut grills, not through bolts
- [bdnews24, Mirpur fire of October 2025](https://bdnews24.com/bangladesh/b4e6dfcac070): 16 people died behind a locked door: why the bolt must always work by hand
- [vogler/SmartLock](https://github.com/vogler/SmartLock): Lessons on weak supplies. No code or files were copied

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
