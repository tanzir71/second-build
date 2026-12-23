# Ask Box

A child holds the button and asks. A computer at home answers, and nothing leaves the house.

![A small purple board with a red light, a small speaker on a short wire and a power bank, next to a laptop that shows a child's questions as text.](images/hero.webp)

Picture from the 3D files, not a photo. Green parts are the ones you make.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $11 to $15 for the board with its speaker. The computer is one you already have. Time: one afternoon. Version 0.3. No soldering.

## Why

Children ask the most questions when nobody has time to answer. A phone answers too, but it also brings videos, adverts and strangers. Ask Box has one button and no screen.

The box is one small board, sold in Dhaka for about Tk 1,350 with its speaker. The microphone, the amplifier, the button and the light are already on it. The speaker plugs in. Nothing is wired and nothing is soldered.

Shops sell this board with a voice program called XiaoZhi on it. That program works through servers on the internet. You replace it with this one. The board is not strong enough to run an AI model, so the thinking happens in a small program on a computer you already have, in your own home. You decide when it answers, which subjects you keep for yourself, and you can read every question later.

## What it does

- Listens only while the button is held. The light on the board is red for exactly that time.
- Gives the microphone its clock signal only while the button is held. A microphone of this kind can send nothing without it.
- Answers in two or three short sentences, out loud, for the age you set.
- Stops at serious words like smoke, bleeding or "I'm scared". It tells the child to go to a grown-up, and marks the question for you.
- Gives you a page with the questions as text, quiet hours, a daily limit and a list of words you want to answer yourself.
- Can keep questions for you when the computer is off, so you can listen together in the evening. You have to switch this on.
- Gets louder and quieter with the two small buttons on its edge.

## What it cannot do

- It does not look after a child. It cannot call anyone, and it will not notice when something is wrong.
- Small AI models make mistakes and sound sure about them. Tell your child that the box can be wrong, and read the answers for the first weeks.
- The list of serious words is in English and it is simple. It misses things. Add words in your own language before you use it.
- Speech programs understand adults better than small children, and big languages better than small ones. Try it with your child's voice before you buy the board: the helper works with typed questions first.
- The microphone always has power. Version 0.2 cut its power with the button; this board cannot do that. What keeps it silent is the program, so you trust the program and not a wire. The program is short and open: read record() in ask_box.ino.
- Nobody here has held this board. Its pin numbers come from three public reports by people who have it. A fourth person wrote that the microphone did not answer on these pins.
- It is a bare board with a small speaker on a wire. It has no case.

## Safety

- Practise what to do in an emergency without the box: who to run to, and which number to call.
- The computer needs a password. The questions of your child are stored on it as text for 7 days, or for as long as you choose.
- Do not leave a child alone because this box exists.
- The board and its speaker are small. Keep them away from children under three.
- The white socket is for the speaker. Never plug a battery into it.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32-S3 voice board with its small speaker (XH-S3E-AI) | 1 | $11 to $15 | Shops call it "Mini ESP32-S3 AI voice development board" or "XiaoZhi AI voice kit". It is purple, 39 by 26 mm, and XH-S3E-AI_V1.0 is printed on its back. The microphone, the amplifier, the buttons and the light are on it. The speaker comes in the same bag and has a small white plug: check that the shop's picture shows it. Some kits add a small screen. This project does not use it. | Another ESP32-S3 board that has an I2S microphone and an I2S amplifier on it, and 8 MB of PSRAM. Change the pin numbers in config.h. A board with a sound chip such as ES8311 does not work with this program.<br>Separate parts on jumper wires, as in version 0.2. The notes say where to find that guide. |

### What you may already have

We have not timed the helper on real computers yet. A small model needs about 2 GB of free memory.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| A computer that is on when the child is home | 1 | $0 | Windows, Mac or Linux with 8 GB of memory. | No computer: use the box only to keep questions for a parent. |
| USB-C cable that carries data | 1 | $0 to $2 | The board has a USB-C socket. The cable has to carry data to put the program on. Many cables only charge. |  |
| Phone charger or power bank, 5 V | 1 | $0 to $5 | Any one. With a power bank a child can carry the box around. |  |

Tools: A computer with the Arduino IDE, once, to put the program on the board.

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

### 4. Plug in the speaker

About 5 minutes.

1. Look at the side of the board with the big metal lid. Next to the USB socket there is one white socket with two pins.
2. Push the speaker's white plug into it. It goes in one way only. Do not force it.
3. The microphone is the tiny metal box on the same side. Never cover it with tape.

![What you need: a USB cable, the small purple board, and its speaker with a white plug.](images/exploded.webp)

**Check:** The plug sits flat in the socket and does not fall out when you lift the speaker by its wire.

Your board has two white sockets, or none: it is another board. Do not guess. Ask the shop which socket is for the speaker.

### 5. Put the program on the board

About 30 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Plug the board into the computer. Open firmware/ask_box/ask_box.ino and pick "ESP32S3 Dev Module".
3. In the Tools menu set USB CDC On Boot to "Enabled", Flash Size to 16MB, PSRAM to "OPI PSRAM", and Partition Scheme to "16M Flash (3MB APP/9.9MB FATFS)". Press Upload. This replaces the program the board came with.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: status
5. Type: sound

**Check:** The last line of status says: memory for sound: ok. After sound you hear three notes.

Upload fails: hold IO0, press RST once, let go of IO0 and press Upload again. "MISSING": the PSRAM setting is wrong. No notes: push the speaker's plug in fully, type volume 100, then sound.

### 6. Connect the box to the helper

About 15 minutes.

1. Type wifi and enter your home Wi-Fi name and password. Type restart.
2. Type helper. Enter the helper address and the box key that ask_helper.py printed.
3. Hold the button marked IO0. Wait for the red light, ask "Why is the sky blue?" and let go.

**Check:** The light turns blue while it thinks, and then you hear an answer.

Three low notes: the box cannot reach the computer. Allow Python in the computer's firewall, for home networks only.

### 7. Give it a place

About 10 minutes.

1. Plug the board into a charger near where your child plays, or into a power bank.
2. Let it rest on its two sockets, with the button and the light on top. The microphone is underneath and needs that gap.
3. To carry it, hold the board on a power bank with a rubber band. Keep the microphone and the speaker free.
4. Any small box you have at home makes a case. Cut a hole for the cable, and leave the button within reach.

**Check:** Ask a question from 30 cm away. On the parent page the words are right.

Wrong words: something covers the microphone, or the speaker lies on top of it.

### 8. Show your child

About 20 minutes.

1. Say what it is: a machine that is often right and sometimes wrong. It is not a person.
2. Show the button and the red light. Say: when it is red, it listens. You can read the questions too, so tell your child that.
3. Practise the emergency plan without the box.

**Check:** Your child can tell you who to run to when something is wrong.

### 9. Optional: keep questions when the computer is off

About 5 minutes.

1. Type: jar on. Now, when there is no answer, the box keeps the recording and plays three rising notes. It holds 20.
2. To listen, open the box's address in a browser. The user is parent, and status shows the password. Delete them after you have answered.

**Check:** Turn off the helper, ask something, and find it on the page.

## Using an AI service on the internet

The helper refuses every address outside your home until you write "allow_internet": true in data/settings.json. Read this first.

Google's Gemini API terms do not allow use in products for people under 18. OpenAI says not to process personal data of children under 13 unless zero data retention is set up, and asks for extra protection for everyone under 18. Rules of other services and the law in your country may differ.

Your child's words would leave your home. The voice recording would not: only the text is sent.

Put a service key in the environment variable ASKBOX_LLM_KEY. Never write it into a file or the firmware.

## If you cannot find this board

Version 0.2 used seven separate parts on jumper wires and a printed box: an ESP32-S3 DevKitC-1, an INMP441 microphone, a MAX98357A amplifier, a speaker, a big button and a red light. Its button cut the power of the microphone.

That guide, its program and the files for the box are in the history of this folder: github.com/tanzir71/second-build/tree/fff5313/projects/ask-box

## The white socket

One of the three reports calls the white socket a battery socket. We think that is a mistake. The pictures show the amplifier chip right behind it and no chip for charging, and the speaker's plug is the only thing in the bag that fits.

If the speaker gets warm or hums as soon as the board has power, unplug it and tell us on GitHub.

## Problems

| What you see | What to do |
| --- | --- |
| Three low notes | The box cannot reach the helper, or a program on the computer stopped. The parent page shows which one. |
| Two falling notes | Not now: quiet hours, the daily limit, or the box is switched off on the parent page. |
| The first word is missing | Wait for the red light before you speak. The microphone needs a tenth of a second to wake up. |
| It hears nothing | The Serial Monitor shows a loudness number after each question. Under 20 means nothing came from the microphone. Tell us on GitHub what is printed on the back of your board: one person wrote that the microphone did not answer on these pins. |
| No sound at all | Push the speaker's plug in fully. Type volume 100, then sound. |
| The sound crackles | Use a stronger USB charger, and make it quieter with the small button. |
| Answers take very long | Use a smaller model, or close other programs. The box waits up to one minute. |
| The board seems dead after you plugged it in | You held the IO0 button while it got power. That puts the board in upload mode. Unplug it, and plug it in again without touching a button. |
| The light is green while it listens | Some lights take their colours in another order. Set LIGHT_RED_AND_GREEN_SWAPPED to 1 in config.h and upload again. |
| The Serial Monitor stays empty | In the Tools menu set USB CDC On Boot to "Enabled" and upload again. |
| The power bank switches off after a minute | The board takes so little power that some power banks think nothing is plugged in. Use a phone charger, or a power bank made for small devices. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Helper | Passed | 13 tests with stand-ins for the AI programs: serious words, quiet hours, limits, wrong keys, no sound left on disk, no address outside the home |
| Sound code | Passed | 17 checks: speech passes the filter, broken files are refused |
| The firmware compiles | Passed | For the ESP32-S3 with 16 MB flash and OPI PSRAM, with version 2.0.17 of the esp32 core |
| With version 3 of the esp32 core | Open | Not done yet |
| On the real board: pins, speaker socket, light, buttons | Open | Not done yet |
| The microphone sends nothing with the button up, measured | Open | Not done yet |
| With real speech and AI programs | Open | Not done yet |
| With a family | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/ask_box/ask_box.ino](firmware/ask_box/ask_box.ino) | The program |
| [firmware/ask_box/config.h](firmware/ask_box/config.h) | Settings, and the board's own pins |
| [firmware/ask_box/wav.h](firmware/ask_box/wav.h) | Sound code |
| [firmware/ask_box/page.h](firmware/ask_box/page.h) | The page for kept questions |
| [helper/ask_helper.py](helper/ask_helper.py) | The program for your computer |
| [helper/parent.html](helper/parent.html) | The parent page |
| [test/test_helper.py](test/test_helper.py) | Tests for the helper |
| [test/test_wav.cpp](test/test_wav.cpp) | Tests for the sound code |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [Mini ESP32-S3 AI voice board, with speaker](https://store.roboticsbd.com/electronics-module/3934-mini-esp32-s3-ai-voice-development-board-robotics-bangladesh.html) | Tk 1,350 | RoboticsBD, Bangladesh |

## Sources

- [RoboticsBD, Mini ESP32-S3 AI voice development board](https://store.roboticsbd.com/electronics-module/3934-mini-esp32-s3-ai-voice-development-board-robotics-bangladesh.html): What is in the bag, and the price in Dhaka
- [xiaozhi-esp32, pull request 2194](https://github.com/78/xiaozhi-esp32/pull/2194): Pin numbers of the XH-S3E-AI board and photos of both sides, by someone who has it
- [Zephyr, pull request 111880](https://github.com/zephyrproject-rtos/zephyr/pull/111880): The same pin numbers, checked on a board by another person
- [xiaozhi-esp32, issue 2206](https://github.com/78/xiaozhi-esp32/issues/2206): A third person for whom these pins work, the amplifier's switch on pin 17, and one person whose microphone did not answer
- [XiaoZhi](https://github.com/78/xiaozhi-esp32): The program the board is sold with. No code was copied
- [TDK InvenSense, INMP441 datasheet](https://microcontroller-course.web.cern.ch/Project_Material/resources/INMP441.pdf): A microphone of this kind: it sends data only on the clock it is given, and wakes up in 85 ms. We do not know the exact microphone on the board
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
