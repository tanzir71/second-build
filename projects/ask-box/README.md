# Ask Box

A child holds the button and asks. A computer at home answers, and nothing leaves the house.

![A green box about as tall as a pencil, with speaker holes, one big white button and a small red light.](images/hero.webp)

Picture from the 3D files, not a photo. Green parts are the ones you make.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $18 to $49 for the box. The computer is one you already have. Time: one weekend. Version 0.2. No soldering.

## Why

Children ask the most questions when nobody has time to answer. A phone answers too, but it also brings videos, adverts and strangers. Ask Box has one button and no screen.

The box itself is a microphone, a speaker and an ESP32-S3. It is not strong enough to run an AI model. The thinking happens in a small program on a computer you already have, in your own home. You decide when it answers, which subjects you keep for yourself, and you can read every question later.

## What it does

- Listens only while the button is held. The button switches the microphone's power, so with the button up the microphone is off. A red light on the same wire shows it.
- Answers in two or three short sentences, out loud, for the age you set.
- Stops at serious words like smoke, bleeding or "I'm scared". It tells the child to go to a grown-up, and marks the question for you.
- Gives you a page with the questions as text, quiet hours, a daily limit and a list of words you want to answer yourself.
- Can keep questions for you when the computer is off, so you can listen together in the evening. You have to switch this on.

## What it cannot do

- It does not look after a child. It cannot call anyone, and it will not notice when something is wrong.
- Small AI models make mistakes and sound sure about them. Tell your child that the box can be wrong, and read the answers for the first weeks.
- The list of serious words is in English and it is simple. It misses things. Add words in your own language before you use it.
- Speech programs understand adults better than small children, and big languages better than small ones. Try it with your child's voice before you buy the parts: the helper works with typed questions first.

## Safety

- Practise what to do in an emergency without the box: who to run to, and which number to call.
- The computer needs a password. The questions of your child are stored on it as text for 7 days, or for as long as you choose.
- Do not leave a child alone because this box exists.

## Parts

### The box

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32-S3-DevKitC-1 board, N16R8 | 1 | $7 to $13 | N16R8 means 16 MB flash and 8 MB PSRAM. The program needs the PSRAM to hold the question. An S3 board without PSRAM does not work. It is sold with its pins on. | N8R8 works if you choose an 8 MB partition scheme with FATFS. |
| INMP441 microphone module, with its pins fitted | 1 | $2 to $8 | Round or square, 6 pins, says I2S. Buy the kind sold with the pins already on it. Online, sellers call that option soldered or welded. If a shop only has loose pins, ask them to fit the pins: most shops do it while you wait. | ICS-43434 module: same wires. |
| MAX98357A amplifier module, with its pins and its screw block fitted | 1 | $3 to $9 | 7 pins, says I2S, and a small green block with two screws for the loudspeaker. Buy it with both already on it. |  |
| Loudspeaker, 50 mm, 4 or 8 ohm, 3 W | 1 | $1 to $3 | With two wires already on it. 50 mm fits the printed front. | From an old radio, TV or toy, if its two wires are still on it. Measure it: 4 to 8 ohm is right. |
| Big push button, 28 mm | 1 | $0.50 to $2 | The kind that springs back. Easy to press for a small hand. Most have two flat tabs at the back. | A button that is sold with wires on it.<br>A doorbell button with two screws. It needs a bigger hole. |
| Red LED 5 mm, 1k resistor, 10k resistor | 1 each | $0.20 to $0.50 | A plain 5 mm red LED. Quarter watt resistors. Their legs are clamped in lever connectors. |  |
| Printed box, front and back | about 140 g | $2 to $7 | PLA or PETG, 3 walls. | A lunch box or a wooden box. Drill holes for the speaker, button, light and microphone. |
| Push-on terminals for the button's tabs, with 15 cm of wire each | 2 | $0.20 to $1 | Flat sockets that slide onto the two tabs, 4.8 mm wide on most buttons. Sold with wire on them, or bare: then squeeze each one onto a stripped wire with pliers. | Two jumper wires with a crocodile clip. Wrap the clips in tape so they cannot touch. |
| Lever connectors with 5 holes | 4 | $0.80 to $2 | Small blocks with orange levers. Lift a lever, push the wire or the leg in, close it, then pull gently. | A screw terminal strip from an electrical shop. |
| Jumper wires, 20 cm: one pack socket to socket, one pack socket to pin | 2 packs, 15 used | $1 to $2.50 | Socket to socket goes from the board's pins to a module's pins. Socket to pin goes from a pin into a lever connector. |  |
| Screws 3 x 10 mm, and tape | 4 | $0.20 to $0.50 | The screws close the box. The tape covers the bare legs of the resistors. |  |

### What you may already have

We have not timed the helper on real computers yet. A small model needs about 2 GB of free memory.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| A computer that is on when the child is home | 1 | $0 | Windows, Mac or Linux with 8 GB of memory. | No computer: use the box only to keep questions for a parent. |
| USB cable and phone charger, or power bank | 1 | $0 to $5 | 5 V, 1 A or more. |  |

Tools: Small screwdriver, pliers, multimeter, computer with a USB cable that carries data, 3D printer or a print shop, if you print the box.

## Wiring

### ESP32-S3

| From | To | Wire | Note |
| --- | --- | --- | --- |
| 3V3 | Big button: first wire | red | join the two in lever block 1 |
| GPIO 7 | Big button: second wire | orange | join the two in lever block 2. This point is MIC POWER |
| MIC POWER | Microphone INMP441: VDD | orange | from lever block 2, never from 3V3 |
| GPIO 4 | Microphone INMP441: SCK | blue |  |
| GPIO 5 | Microphone INMP441: WS | green |  |
| GPIO 6 | Microphone INMP441: SD | yellow |  |
| GND | Microphone INMP441: GND and L/R | black | two wires from lever block 4 |
| MIC POWER | Red light: 1k resistor | orange | one leg in lever block 2, the other in block 3 |
| 1k resistor | Red light: long leg of the LED | orange | both in lever block 3. It lights when the microphone has power |
| GND | Red light: short leg of the LED | black | in lever block 4 |
| MIC POWER | 10k resistor: one leg | orange | in lever block 2 |
| GND | 10k resistor: other leg | black | in lever block 4. It pulls MIC POWER to zero when the button is up |
| GPIO 15 | Amplifier MAX98357A: BCLK | blue |  |
| GPIO 16 | Amplifier MAX98357A: LRC | green |  |
| GPIO 17 | Amplifier MAX98357A: DIN | yellow |  |
| GPIO 18 | Amplifier MAX98357A: SD | purple | low = silent |
| 5V | Amplifier MAX98357A: VIN | red |  |
| GND | Amplifier MAX98357A: GND | black |  |

### Amplifier

| From | To | Wire | Note |
| --- | --- | --- | --- |
| + | Loudspeaker: either wire | red | under a screw of the green block |
| - | Loudspeaker: other wire | black | under the other screw. Never to GND |

## Build

### 1. Try the answers first, without the box

About 60 minutes.

1. On your computer install Python 3.9 or newer and Ollama. In a terminal type: ollama pull gemma3:1b
2. Install the voice. In the helper folder type: python3 -m pip install piper-tts, then: python3 -m piper_tts.download_voices en_US-lessac-medium --data-dir voices
3. Type: python3 ask_helper.py. It prints an address and a password for the parent page. Open it.
4. Under "Try a question" type ten questions your child really asks. Read the answers.

**Check:** You are happy with at least eight of the ten answers.

Try a bigger model, like gemma3:4b, by writing {"llm_model": "gemma3:4b"} in data/settings.json. If the answers are still poor, stop here. You have spent nothing.

### 2. Add the listening program

About 40 minutes.

1. Get whisper.cpp from github.com/ggml-org/whisper.cpp and build it as its page explains. Download the model called base, or base.en for English only.
2. Start its server: whisper-server -m models/ggml-base.en.bin
3. In the helper folder type: python3 ask_helper.py --check

**Check:** Three lines start with "ok", and the second one shows the words it heard.

The line that says PROBLEM names the program that does not answer.

### 3. Set the rules for your family

About 20 minutes.

1. On the parent page set the age, the language, the quiet hours and the daily limit.
2. Write what a child should do when it is serious, like: Go to Mrs Akter next door.
3. Add words you want to answer yourself.
4. Open ask_helper.py and add serious words in your own language to the list called URGENT.

**Check:** Type "I smell smoke" under Try a question. The answer sends the child to the person you named.

### 4. Put the program on the board

About 30 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/ask_box/ask_box.ino and pick "ESP32S3 Dev Module".
3. In the Tools menu set Flash Size to 16MB, PSRAM to "OPI PSRAM", and Partition Scheme to "16M Flash (3MB APP/9.9MB FATFS)". Press Upload.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

**Check:** The last line says: memory for sound: ok

"MISSING": the PSRAM setting is wrong, or the board has no PSRAM.

### 5. Wire it on the table

About 60 minutes.

1. Nothing is soldered. Push the socket of a jumper wire onto a pin. To join wires, lift a lever of a lever block, push the pin or the bare leg in and close it. Pull gently to check.
2. Slide the two push-on terminals onto the button's tabs.
3. Block 1: a wire from 3V3 and the button's first wire.
4. Block 2 is MIC POWER: the button's second wire, a wire to GPIO 7, a wire to the microphone's VDD, one leg of the 1k resistor and one leg of the 10k resistor.
5. Block 3: the other leg of the 1k resistor and the long leg of the LED.
6. Block 4 is GND: a wire to a GND pin of the board, the short leg of the LED, the other leg of the 10k resistor, and two wires to the microphone, for GND and L/R.
7. The microphone's plus wire comes from the button, not from 3V3. This is what makes the box private.
8. Wire the amplifier as in the table. Put the loudspeaker's two wires under the screws of its green block, and keep them away from the microphone's wires.

**Check:** Type: volume 60. You hear three notes. Hold the button: the red light goes on. Let go: it goes off.

No sound: check that the amplifier's VIN has 5 V.

### 6. Prove that the microphone is off

About 5 minutes.

1. Set the multimeter to volts. Measure between the microphone's VDD and GND with the button up.
2. Hold the button and measure again.

**Check:** Button up: close to 0 V. Button down: about 3.3 V.

More than 0.5 V with the button up: the microphone still gets power through another wire. Please report it on GitHub, and do not use the box until it is solved.

### 7. Connect the box to the helper

About 15 minutes.

1. Type wifi and enter your home Wi-Fi name and password. Type restart.
2. Type helper. Enter the helper address and the box key that ask_helper.py printed.
3. Hold the button, wait for the red light, ask "Why is the sky blue?" and let go.

**Check:** The board's light turns blue while it thinks, and then you hear an answer.

Three low notes: the box cannot reach the computer. Allow Python in the computer's firewall, for home networks only.

### 8. Close the box

About 40 minutes.

1. Wrap the bare legs of the two resistors and of the LED with tape, so they cannot touch anything.
2. Glue the microphone behind its small hole, with the hole of the module facing out.
3. Press the loudspeaker into its ring, and fix it with a few drops of hot glue.
4. Push the button and the red light through the front. Screw on the back.

![The box taken apart: button, green front with the speaker behind it, circuit board and green back.](images/exploded.webp)

**Check:** Ask a question from 30 cm away. On the parent page the words are right.

Wrong words: check that nothing covers the small hole.

### 9. Show your child

About 20 minutes.

1. Say what it is: a machine that is often right and sometimes wrong. It is not a person.
2. Show the red light. Say: when it is red, it listens. You can read the questions too, so tell your child that.
3. Practise the emergency plan without the box.

**Check:** Your child can tell you who to run to when something is wrong.

### 10. Optional: keep questions when the computer is off

About 5 minutes.

1. Type: jar on. Now, when there is no answer, the box keeps the recording and plays three rising notes. It holds 20.
2. To listen, open the box's address in a browser. The user is parent, and status shows the password. Delete them after you have answered.

**Check:** Turn off the helper, ask something, and find it on the page.

## Using an AI service on the internet

The helper refuses every address outside your home until you write "allow_internet": true in data/settings.json. Read this first.

Google's Gemini API terms do not allow use in products for people under 18. OpenAI says not to process personal data of children under 13 unless zero data retention is set up, and asks for extra protection for everyone under 18. Rules of other services and the law in your country may differ.

Your child's words would leave your home. The voice recording would not: only the text is sent.

Put a service key in the environment variable ASKBOX_LLM_KEY. Never write it into a file or the firmware.

## Problems

| What you see | What to do |
| --- | --- |
| Three low notes | The box cannot reach the helper, or a program on the computer stopped. The parent page shows which one. |
| Two falling notes | Not now: quiet hours, the daily limit, or the box is switched off on the parent page. |
| The first word is missing | Wait for the red light before you speak. The microphone needs a tenth of a second to wake up. |
| It hears nothing | The Serial Monitor shows a loudness number after each question. Under 20 means the microphone is not connected: check SD, and L/R to GND. |
| The sound crackles | Use a stronger USB charger, and lower the volume. |
| Answers take very long | Use a smaller model, or close other programs. The box waits up to one minute. |
| The shop only has the microphone or the amplifier with loose pins | Ask the shop to fit the pins. Most electronics shops do it while you wait. Online, pick the option called soldered or welded. |
| The red light stays off when you hold the button | A leg is loose in a lever block, or the LED is the wrong way round. Its long leg goes to the 1k resistor. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Helper | Passed | 13 tests with stand-ins for the AI programs: serious words, quiet hours, limits, wrong keys, no sound left on disk, no address outside the home |
| Sound code | Passed | 17 checks: speech passes the filter, broken files are refused |
| Firmware | Passed | Compiles for the ESP32-S3 with Arduino core 3.3.13 |
| With real speech and AI programs | Open | Not done yet |
| Microphone power, measured | Open | Not done yet |
| With a family | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/ask_box/ask_box.ino](firmware/ask_box/ask_box.ino) | The program |
| [firmware/ask_box/config.h](firmware/ask_box/config.h) | Pins |
| [firmware/ask_box/wav.h](firmware/ask_box/wav.h) | Sound code |
| [firmware/ask_box/page.h](firmware/ask_box/page.h) | The page for kept questions |
| [helper/ask_helper.py](helper/ask_helper.py) | The program for your computer |
| [helper/parent.html](helper/parent.html) | The parent page |
| [test/test_helper.py](test/test_helper.py) | Tests for the helper |
| [test/test_wav.cpp](test/test_wav.cpp) | Tests for the sound code |
| [cad/params.scad](cad/params.scad) | Sizes of the box |
| [cad/front.scad](cad/front.scad) | Front, OpenSCAD source |
| [cad/front.stl](cad/front.stl) | Front, ready to print |
| [cad/back.scad](cad/back.scad) | Back, OpenSCAD source |
| [cad/back.stl](cad/back.stl) | Back, ready to print |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32-S3 DevKitC-1 N16R8](https://techshopbd.com/product/esp32-s3-devkitc1-n16r8-development-board-dual-usb-type-c) | Tk 940 | TechShopBD, Bangladesh |
| [INMP441 microphone](https://techshopbd.com/product/inmp441-omnidirectional-microphone-module) | Tk 260 | TechShopBD, Bangladesh |
| [INMP441 microphone](https://probots.co.in/inmp441-mems-high-precision-omnidirectional-microphone-module-i2s.html) | ₹429 | Probots, India |
| [INMP441 microphone](https://store.nerokas.co.ke/index.php) | KSh 1,000 | Nerokas, Kenya |
| [MAX98357A amplifier](https://store.roboticsbd.com/electronics-module/2919-max98357a-i2s-dac-class-d-mono-amplifier-module-robotics-bangladesh.html) | Tk 450 | RoboticsBD, Bangladesh |
| [MAX98357A amplifier](https://store.nerokas.co.ke/index.php) | KSh 1,100 | Nerokas, Kenya |
| [Lever connector](https://store.roboticsbd.com/home-automation-robotics-bangladesh/1775-224-wago-221-compatible-electrical-connectors-wire-block-clamp-terminal-robotics-bangladesh.html) | Tk 25 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to pin, 20 pieces](https://store.roboticsbd.com/cables-wire/2640-male-to-female-jumper-wires-20-pcs-20cm-robotics-bangladesh.html) | Tk 55 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to socket, 40 pieces](https://othoba.com/20-pcs-male-to-male-male-to-female-female-to-female-jumper-wire-connection-wire-for-breadboard-20-cm-254mm-40pcs-female-female-robotronicsbd-970583) | Tk 160 | Othoba, Bangladesh |

## Sources

- [TDK InvenSense, INMP441 datasheet](https://microcontroller-course.web.cern.ch/Project_Material/resources/INMP441.pdf): Supply current of 2.2 mA, wake-up time of 85 ms, clock range
- [Analog Devices, MAX98357A](https://www.analog.com/en/products/max98357a.html): Supply range and output power
- [Adafruit, MAX98357 pins](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts): What the SD pin does
- [Espressif, ESP32-S3-DevKitC-1 guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html): Pins 35 to 37 are taken by the PSRAM, light on pin 48 or 38
- [UNICEF, Guidance on AI and children 3.0, December 2025](https://www.unicef.org/innocenti/reports/policy-guidance-ai-children): Safety, privacy and openness toward children as design goals
- [UNICEF, When AI becomes a friend, 2026](https://www.unicef.org/documents/when-ai-becomes-friend-child-rights-risks): Why the box says it is a machine and sends serious questions to a person
- [US FTC, COPPA policy on voice recordings](https://ftc.gov/system/files/documents/public_statements/1266473/coppa_policy_statement_audiorecordings.pdf): Delete the recording as soon as it has been used
- [Gemini API additional terms](https://ai.google.dev/gemini-api/terms): Not for people under 18
- [OpenAI, Under 18 API guidance](https://developers.openai.com/api/docs/guides/safety-checks/under-18-api-guidance): Limits for children under 13 and under 18
- [Ollama, OpenAI compatible address](https://docs.ollama.com/api/openai-compatibility): How the helper asks the model
- [whisper.cpp](https://github.com/ggml-org/whisper.cpp): Speech to text server, MIT licence
- [Piper](https://github.com/OHF-Voice/piper1-gpl): Text to speech, GPL licence. Installed separately, not included here
- [OpenToys](https://github.com/akdeb/OpenToys): A related project that runs on a Mac. No code was copied

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
