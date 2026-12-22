# Door Hand

Turns the lock you already have, from a button or from your phone. Your key still works.

![A green bracket on the inside of a door holds a black servo over a green hand wheel. A small white box with a button sits beside it.](images/hero.webp)

Picture from the 3D files, not a photo. Green parts are the ones you make.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $29 to $68 for all parts, with printing at home. Time: two evenings. Version 0.1.

## Why

Smart locks are expensive and replace a lock that works. Door Hand sits on the inside of the door and turns the knob of the lock you have. Nothing outside changes, so nobody can see it, and you keep your keys.

The motor never holds on to the lock. It pushes, then moves back to a resting place where it touches nothing. So a hand inside or a key outside can always turn the lock, also when the power is out or the motor is broken.

## What it does

- Locks and unlocks from a button inside, from your phone at home, or from far away.
- Checks that the door is shut before it locks, and checks that the lock really turned.
- Gives every phone its own key. You can remove one phone without changing the others. Up to 4 phones.
- Signs every message. The message server in between cannot open your door, repeat an old command or read what you sent.
- Has a second version for sliding bolts, with a different arm and the same electronics.

## What it cannot do

- It fits locks with a turning knob inside that moves a quarter turn, and sliding bolts up to 40 mm. It cannot turn a key that needs one or two full turns.
- A door that has to be pulled or lifted before the lock turns will get stuck. Fix the door first.
- It does not make the door stronger. It is only as strong as the lock you have.
- A phone that can open the door is a key. If you lose the phone, remove its key the same day.

## Safety

- People must be able to get out in a fire, in the dark, without a phone or a key. Turn the wheel by hand with the power off before you use it, and show everyone at home.
- Never fit the sliding bolt version on the only door. A sliding bolt has no keyhole outside, so if the motor stops you cannot get in.
- Always carry the metal key. Leave one with a neighbour for the first month.
- If you rent, or if this is a shared or public building, ask first. Fire rules may not allow it.

## Parts

### Everything you need

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit V1 board | 1 | $5 to $9 | Any board with an ESP32-WROOM-32 and 30 or 38 pins. | NodeMCU-32S: same pins, printed as P18 instead of D18. |
| DS3218 servo, the 270 degree version, with round metal horn | 1 | $14 to $32 | It has to say 270. The 180 degree version cannot reach both ends. | RDS3218 or DS3225, 270 degrees, same size.<br>For a sliding bolt the 180 degree version is enough. |
| 5 V 3 A adapter | 1 | $3 to $6 | A weak adapter makes the board restart when the motor starts. | A 12 V router adapter with an LM2596 module set to 5 V. |
| Door alarm switch (reed switch with magnet) | 2 | $1 to $3 | One senses the door, one senses the wheel. | A reed switch from an old bicycle computer. |
| Small round magnet, 8 x 3 mm | 1 | $0.30 to $1 | Goes in the wheel. | A magnet from broken earphones or a phone case. |
| Push button | 1 | $0.30 to $1 | The kind that springs back. | A doorbell button. |
| Active buzzer module | 1 | $0.50 to $1 | Three pins. | A buzzer from an old computer or UPS. |
| Capacitor, 1000 µF, 10 V or more | 1 | $0.20 to $0.50 | Evens out the power when the motor starts. | Two of 470 µF side by side, from an old power supply. |
| Printed parts: wheel, fork, bridge | about 110 g | $2 to $6 | PETG or PLA, 4 walls, 40 % infill. A print shop can do it from the files. | Hardwood and 6 mm plywood, with two M6 bolts as the fork's posts. The sizes are in params.scad. |
| Screws: M3 x 10 (6), M4 x 16 with nuts (4), wood screws 4 x 20 (4) | 1 set | $1 to $3 | Any hardware shop. Measure your door before you buy the wood screws. | Strong double sided tape for the bridge if you cannot drill the door. Check it every month. |
| Small box, circuit board with holes, wire | 1 set | $2 to $5 | Big enough for the board and the buzzer, about 100 x 70 x 30 mm. | A soap box or an electrical switch box. |

### Optional

Keeps the motor working in a power cut. The key and the wheel work without it.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| 5 V backup module with 18650 cell | 1 | $5 to $10 | It has to give 3 A. Many give only 1 A and the board will restart. | A power bank that can charge and give power at the same time. |

Tools: Soldering iron, multimeter, drill, ruler or calliper, computer with a USB cable that carries data, 3D printer or a print shop.

## Wiring

### ESP32 DevKit

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GPIO 18 | Servo: Signal (white or yellow) | yellow |  |
| VIN 5 V | Servo: Plus (red) | red | straight from the adapter, thick wire |
| GND | Servo: Minus (black or brown) | black | 1000 µF between plus and minus |
| GPIO 32 | Lock switch, by the wheel: either wire | white | closed when locked |
| GND | Lock switch, by the wheel: other wire | black |  |
| GPIO 33 | Door switch, on the frame: either wire | white | closed when shut |
| GND | Door switch, on the frame: other wire | black |  |
| GPIO 25 | Inside button: one side | blue |  |
| GND | Inside button: other side | black |  |
| GPIO 26 | Buzzer module: I/O or S | purple |  |
| 3V3 | Buzzer module: VCC | red |  |
| GND | Buzzer module: GND | black |  |

### 5 V 3 A adapter

| From | To | Wire | Note |
| --- | --- | --- | --- |
| Plus | ESP32: VIN | red |  |
| Minus | ESP32: GND | black |  |

## Build

### 1. Measure your lock

About 20 minutes.

1. Turn the knob inside by hand. It has to move a quarter turn between locked and unlocked, without pulling the door.
2. Hang a 1 litre bottle of water from a 10 cm stick fixed to the knob. If the knob turns, the servo is strong enough: it has about twice that force.
3. Measure the knob: length, thickness, and how far it stands out. Write the three numbers at the top of params.scad.
4. Check that there is 80 mm of free door above and below the middle of the knob.

**Check:** The bottle turns the knob in both directions.

It does not turn: oil the lock, fix the hinges, and try again. A stiff lock will wear out the motor.

### 2. Make the three parts

About 300 minutes.

1. Open hand_wheel.scad, fork.scad and bridge.scad in OpenSCAD. They read your numbers. Press F6, then export each as STL.
2. Print the wheel with the bar facing up, the fork with the posts facing up, and the bridge lying on its side.
3. Print a wheel first and try it on the lock before you print the rest.

![The parts in order: servo, green bridge, green fork, green hand wheel, and the lock on the door.](images/exploded.webp)

**Check:** The wheel slides over the knob with less than 1 mm of play, and turns the lock by hand.

Too tight or too loose: change turn_len or turn_thick by 0.5 mm and print again.

### 3. Put the program on the board

About 30 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/door_hand/door_hand.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

**Check:** It prints a lock id and says the angles are NOT SAVED.

### 4. Wire it on the table

About 60 minutes.

1. Solder the wires as in the diagram. The servo's plus and minus go straight to the adapter, not through the board.
2. Solder the capacitor across the servo's plus and minus. The stripe is minus.
3. Do not screw the fork to the servo yet.

**Check:** Type: go 100, then: go 170. The servo turns both ways and the board does not restart.

The board restarts: the adapter is too weak or the servo wires are too thin.

### 5. Fit the wheel and the switches

About 40 minutes.

1. Glue the small magnet into the hole in the back of the wheel's edge.
2. Put the wheel on the knob and tighten its two M3 screws.
3. Lock the door by hand. Hold one reed switch next to the magnet and type status until it says "bolt switch: locked". Fix the switch there.
4. Fix the other reed switch on the door frame and its magnet on the door.

**Check:** Turn the wheel by hand and open and close the door. Every time, status shows the truth.

It always says locked: move the switch a few millimetres away from the magnet.

### 6. Fit the servo

About 40 minutes.

1. Screw the servo on the bridge. Type: go 135. This is the middle, and the resting place.
2. Unlock the door, so the bar on the wheel shows the unlocked position.
3. Screw the fork on the servo so its two posts are halfway between the ends of the bar, at 45 degrees to it.
4. Hold the bridge over the wheel with the servo's centre in line with the wheel's centre. Mark the four holes, drill, and screw it on.

**Check:** With the fork at rest, turn the wheel by hand from end to end. It never touches the fork.

It touches: the bridge is not centred, or the fork is not at 45 degrees.

### 7. Teach it the angles

About 20 minutes.

1. Keep the door open, so nobody gets locked in or out.
2. Type go 145, go 155 and so on, in small steps, until the lock is fully turned. Note the number. Go back with: go 135.
3. Do the same downward from 135 for the other direction.
4. Type rest 135, then lock and unlock with your two numbers, then: save. A normal result is close to 243 and 27.

**Check:** Hold the door switch closed with its magnet. Type lock, then unlock. After each move the fork goes back to rest and you hear one short beep.

Five long beeps mean stuck. Lock and unlock may be swapped: exchange the two numbers.

### 8. Do the safety test

About 10 minutes.

1. Lock the door from inside with the motor. Pull out the power.
2. Get out by turning the wheel by hand. Do it with your eyes closed.
3. Go outside, lock with the metal key, and unlock with the metal key.
4. Let everyone who lives there do the same.

**Check:** Every person gets out in a few seconds without help.

Do not use Door Hand on this door until this works.

### 9. Add your phone, at home

About 15 minutes.

1. Type wifi and enter your home Wi-Fi name and password. Type restart.
2. Type addkey and a name, like: addkey Rina. It prints a phone code that starts with DH1.
3. On the phone open http://doorhand.local, or the address that status shows. Paste the code and press Save.
4. Then delete the message or note you used to send yourself the code.

**Check:** Check, Lock and Unlock work from the phone while it is on your home Wi-Fi.

The page does not open: use the number address from status. Some phones do not know .local names.

### 10. Optional: use it away from home

About 45 minutes.

1. You need a message server (MQTT) with a password and encryption. You can run Mosquitto on your own server, or use a hosted one with a free plan.
2. Type server and answer its questions. Type restart, then remove the old key and make a new one with addkey: the new phone code holds the server address too.
3. Put the two files from the remote folder on any https website you have. Open the page on the phone and paste the new code. The page holds no secrets, only the phone does.

**Check:** Turn off the phone's Wi-Fi. Press Check on mobile data. It answers in a few seconds.

"The lock is not online": the lock lost its Wi-Fi, or the server name is wrong. The Serial Monitor shows "message server: connected" when it is right.

## Problems

| What you see | What to do |
| --- | --- |
| Five long beeps | The lock did not turn fully. Push the door shut with your hand and try again. If that helps, adjust the hinges or the strike plate. |
| Three quick beeps | The door is open, so it will not lock. Check the door switch if the door is shut. |
| It locks but says stuck | The lock switch is too far from the magnet. Move it closer and check with status. |
| The servo hums at rest | The fork is touching something. Check that the wheel turns freely by hand, then adjust the rest angle by a few degrees. |
| The board restarts when it moves | Use a 3 A adapter, short thick wires to the servo, and check the capacitor. |
| "The lock did not accept this key" | The key was removed, or the phone code is from before you typed server. Make a new one with addkey. |
| A phone is lost | Connect the USB cable, type status to see the numbers, then removekey and the number. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Remote link, lock side | Passed | 26 checks: wrong key, old command sent again, changed message, late message, 200,000 random messages. None opened the lock |
| Remote link, phone side | Passed | The phone page's code locked and unlocked a simulated lock through a real Mosquitto server |
| Fork and wheel | Passed | Checked in the 3D files: no contact at rest over the whole quarter turn, 2.9 mm of air |
| Firmware | Passed | Compiles for the ESP32 with Arduino core 3.3.13 |
| On a real door | Open | Not done yet |
| Review by a security specialist | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/door_hand/door_hand.ino](firmware/door_hand/door_hand.ino) | The program |
| [firmware/door_hand/config.h](firmware/door_hand/config.h) | Pins and servo range |
| [firmware/door_hand/lock_protocol.h](firmware/door_hand/lock_protocol.h) | The signed messages, with an explanation |
| [firmware/door_hand/turn_logic.h](firmware/door_hand/turn_logic.h) | How far the fork turns |
| [remote/index.html](remote/index.html) | The phone page |
| [remote/doorhand.js](remote/doorhand.js) | The phone's side of the signed messages |
| [test/test_protocol.cpp](test/test_protocol.cpp) | Attacks on the link that have to fail |
| [test/test_remote.mjs](test/test_remote.mjs) | Phone page against a simulated lock |
| [test/test_turn.cpp](test/test_turn.cpp) | Fork angles |
| [test/check_geometry.py](test/check_geometry.py) | Collision check of the 3D files |
| [cad/params.scad](cad/params.scad) | Your lock's measurements go here |
| [cad/hand_wheel.scad](cad/hand_wheel.scad) | Wheel, OpenSCAD source |
| [cad/hand_wheel.stl](cad/hand_wheel.stl) | Wheel for a 34 x 9 mm knob |
| [cad/fork.scad](cad/fork.scad) | Fork, OpenSCAD source |
| [cad/fork.stl](cad/fork.stl) | Fork, ready to print |
| [cad/bridge.scad](cad/bridge.scad) | Bridge, OpenSCAD source |
| [cad/bridge.stl](cad/bridge.stl) | Bridge for a knob that stands out 16 mm |
| [cad/slide_bolt_fork.scad](cad/slide_bolt_fork.scad) | Arm for sliding bolts, OpenSCAD source |
| [cad/slide_bolt_fork.stl](cad/slide_bolt_fork.stl) | Arm for a bolt with 40 mm travel |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [DS3218 servo, 270 degrees](https://store.roboticsbd.com/motor/2674-dsservo-ds3218-20kg-digital-metal-servo-with-metal-servo-horn-270-degree-robotics-bangladesh.html) | Tk 2,990 | RoboticsBD, Bangladesh |
| [RDS3218 servo, 270 degrees](https://probots.co.in/rds3218-digital-servo-20kg-dual-shaft-270-degree-with-metal-bracket-water-resistant.html) | ₹2,799 | Probots, India |
| [ESP32 DevKit V1](https://techshopbd.com/product/esp32-development-board-devkit-v1-usb-type-c) | Tk 680 | TechShopBD, Bangladesh |
| [ESP32 38 pin board](https://probots.co.in/esp32-wroom-32-nodemcu-38-pin-micro-usb-development-board.html) | ₹499 | Probots, India |

## Sources

- [I Dig Hardware, Decoded: deadbolts in a means of egress](https://idighardware.com/2023/06/decoded-deadbolts-in-a-means-of-egress/): Exit doors must open from inside without a key, a tool or special knowledge
- [RoboticsBD, DS3218 270 degree servo](https://store.roboticsbd.com/motor/2674-dsservo-ds3218-20kg-digital-metal-servo-with-metal-servo-horn-270-degree-robotics-bangladesh.html): Torque 19 kg·cm at 5 V, body size, price
- [DS3235-270 servo datasheet, University of Rochester](https://hajim.rochester.edu/me/sites/kelley/me240/DS3235-270_datasheet.pdf): 270 degrees for pulses of 500 to 2500 microseconds, about 2 A when blocked, from the bigger model of the same family
- [vogler/SmartLock](https://github.com/vogler/SmartLock): Lessons on weak supplies and touch wake-up. No code or files were copied
- [itsMe Attachable Smart Lock, MIT licence](https://github.com/IChowdhury01/itsMe-Attachable-Smart-Lock): An earlier clip-on lock with a servo. No code or files were copied

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
