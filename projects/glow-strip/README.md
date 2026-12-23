# Glow Strip

A strip of colour lights that you set from your phone: colour, brightness, a sleep timer and a wake-up light that grows before your alarm. No app and no cloud.

![An ESP32 board on a USB cable to a white charger. Three jumper wires, red, green and black, run from three pins at one corner of the board to the small plug of a light strip. The strip runs across the table and its lights glow warm orange. A phone shows a page called Glow Strip: "On", a row of round colour buttons, and "Wake-up light 06:30, Monday to Friday".](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $12 to $24 for the board, a 5 metre roll of lights and one pack of jumper wires. A shorter strip costs less. Time: 45 minutes. Version 0.1. No soldering.

## Why

A strip of colour lights behind a shelf or under a bed costs little. The small remote in the box does little: a few colours, and no timer you can trust.

The usual answer is a ready-made controller with an app and an account. This is a board, three wires and one page that the board serves itself.

The part we like best: the light comes up slowly, from a faint red to a warm white, in the twenty minutes before you have to be awake.

## What it does

- Sets one colour for the whole strip: ten ready colours, or any other.
- Sets the brightness from 1 to 100. The steps are finer at the dark end, where the eye sees them best.
- Has three moving looks: colours that wander along the strip, a candle, and slow breathing.
- A sleep timer: off after 15, 30, 60 or 120 minutes. It fades out in the last minute.
- A wake-up light: it starts 10 to 60 minutes before the time you set, on the days you pick, and stays on for half an hour.
- Keeps the strip under a power limit by dimming all lights by the same part. The page says when it does.
- Comes back as it was after a power cut.
- The BOOT button on the board switches it by hand. Changing anything from the page needs a key of six digits.

## What it cannot do

- For WS2812B strips at 5 volts, and strips that take the same signal. Not for 12 volt strips, and not for strips with a fourth, white light in each light.
- The board gives 3.3 volts on the data wire and the strip's data sheet asks for a little more. It works for many people and it is not promised. See Problems if the lights show odd colours.
- With its power through the board, the strip gets 400 mA at most. That is a pleasant glow from 30 lights, and a dim one from a whole roll of 150.
- The power the page shows is our sum, 20 mA for each colour of each light at full. It is not measured.
- One colour for the whole strip. No patterns of your own, no music, no second strip. WLED does all of that and far more.
- The wake-up light needs the clock. The board gets the time from the internet, or from your phone when you open the page with the key. After a power cut with no internet it does not know the time until then.
- The sleep timer is forgotten in a power cut. The light comes back on.
- Up to 300 lights.
- The lights may flicker for a blink while the Wi-Fi is busy. We do not know how often.
- Nobody has run it on a real board yet.
- The page is in English only so far.

## Safety

- Only for strips marked 5 V. A 12 volt strip needs a 12 volt supply, and 12 volts on the board destroys it.
- Do not raise POWER_LIMIT_MA while the strip gets its power through the board. The thin jumper wires and a small part on the board carry all of it and get hot.
- Unroll the strip before you switch it on. A roll that stays rolled up gets warm.
- Pull the charger out before you join or move a wire. Join GND first.
- The clear coat on some strips keeps water off the strip. It does nothing for the board and the plug. Keep those dry.
- The key is six digits and the page is not encrypted. It stops family and guests from changing things by mistake. It is not a lock against someone who attacks your Wi-Fi.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins, with its pins fitted | 1 | $4 to $7 | Ask the shop if the pins are already soldered on. Most are sold that way. | A 38 pin ESP32 board. Find the pins by the names printed next to them. |
| WS2812B light strip, 5 V, with a plug on its end | 1 roll, or a piece of one | $8 to $16 | Also sold as "addressable RGB strip" or "NeoPixel strip". Look for 5 V and WS2812B on the listing. 30 lights a metre is enough. The plug with three holes on its end is what makes it work without soldering. | A shorter piece, if the shop cuts it and the end with the plug is yours.<br>An 8 light stick or a ring, only if it is sold with pins fitted. Most are sold bare and need soldering. |
| Jumper wires, socket to pin, 20 cm | 1 pack, 3 used | $0.30 to $1 | Also sold as "male to female". The socket end goes on a pin of the board. The pin end goes into the plug of the strip. |  |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 | $0 to $2 | Most of these boards take micro USB. It has to carry data for the first step. Many cables only charge. |  |
| Phone charger, 5 V, 2 A | 1 | $0 to $3 | A charger that says 2 A or more. A weak one makes the board start again when the light goes on. |  |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone or a computer to open the page.

## Wiring

### ESP32 board

| From | To | Wire | Note |
| --- | --- | --- | --- |
| GND | Light strip: GND | black | first. On many strips this wire is white |
| VIN | Light strip: +5V | red | the board passes on the 5 volts of the charger |
| GPIO 13 | Light strip: DIN | green | printed as D13. The end of the strip marked DIN or DI, not DO |

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/glow_strip/glow_strip.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The things to buy, side by side: an ESP32 board, three jumper wires and a piece of light strip.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set", a key of six digits, and "lights: 30 on GPIO 13".

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Join the strip

About 10 minutes.

1. Pull the USB cable out of the board.
2. Find the start of the strip. Small arrows on the strip point away from it, and the first pad says DIN or DI. The plug on that end has three holes.
3. Read what is printed next to the three pads: +5V, DIN and GND. Follow each to its hole in the plug. The colours of the wires differ between makers, so go by the print.
4. On the board find three pins next to each other at the corner by the USB socket: VIN, GND and D13.
5. Push the socket ends of three jumper wires on those pins and the pin ends into the plug: GND to GND, VIN to +5V, D13 to DIN.
6. Count the lights on your strip. Plug the board in and type in the Serial Monitor: lights and the number, such as lights 150
7. Type: on

![An ESP32 board on a USB cable to a white charger. Three jumper wires, red, green and black, run from three pins at one corner of the board to the small plug of a light strip. The strip runs across the table and its lights glow warm orange. A phone shows a page called Glow Strip: "On", a row of round colour buttons, and "Wake-up light 06:30, Monday to Friday".](images/hero.webp)

**Check:** Every light on the strip glows warm white.

Nothing lights: the wires are on the wrong end of the strip, or +5V and GND are swapped. Pull the cable out at once and check. Only the first few light: type lights and the right number.

### 4. Open the page

About 5 minutes.

1. On a phone on the same Wi-Fi, open http://glowstrip.local or the number that status showed.
2. Type the key at the bottom of the page. Status shows it.
3. Tap a colour. Move the brightness.

**Check:** The strip follows within a second. The page says how many milliamperes the strip takes by our sum.

"Wrong key": read the key again from status. The page says "Dimmed": that is the power limit at work, and it is right for a long strip.

### 5. Set the wake-up light

About 5 minutes.

1. Under "Wake-up light" set the time you want to be awake, how long before the light starts, and the days.
2. Tap "Save and switch on".
3. For a try, set a time three minutes from now. The light then starts at once, part of the way up.
4. Tap Off to end the try. Set your real time and save again.

**Check:** The page says "The board's clock says" and the right day and time. In the try, the strip turns to an orange light that grows, and the top of the page says "Morning light".

"The board does not know the time yet": type the key and open the page again. The phone then gives the board the time.

## More light

One light at full white takes about 60 mA. Thirty take 1.8 A and a roll of 150 takes 9 A. No board and no jumper wire carries that.

For more light the strip needs a 5 volt power supply of its own, joined to the two loose wires that most rolls have next to the plug, with a screw adapter for the round plug of the supply.

Then take the red wire off VIN, so the board keeps its own charger, and leave GND and D13 joined. Raise POWER_LIMIT_MA in config.h to what the supply gives, less a fifth.

We have not tried this, and we have not looked up a price for the supply and the adapter in Bangladesh.

## Use it from a program

Switch it on in red at half brightness: curl -d "to=on&colour=ff0000&bright=50&mode=0&key=123456" http://glowstrip.local/api/look

mode is 0 steady, 1 colours, 2 candle, 3 breathe. Off after 30 minutes: curl -d "minutes=30&key=123456" http://glowstrip.local/api/sleep

http://glowstrip.local/api/state gives everything the page shows, as JSON.

## The commands over USB

status shows the Wi-Fi, the key, the number of lights, the power by our sum and the clock.

lights and a number sets how many lights the strip has. on and off switch it.

wifi asks for the name and password of your Wi-Fi. restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick glow-strip. It shows a strip of 30 lights that is on in warm white.

## Problems

| What you see | What to do |
| --- | --- |
| glowstrip.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| Nothing lights | Check the three wires against the print on the strip. The data wire has to go into the end marked DIN. A strip does nothing when fed from its far end. |
| The pins of the jumper wires do not go into the plug | Some strips have the other kind of plug on the start, with pins inside. Those rolls come with a short matching lead with bare ends. Join each bare end to the pin of a jumper wire in a small lever connector. We have not tried this. |
| The first light shows a wrong colour, or the strip flashes at random | The data signal is too weak for this strip. Use the shortest wire you have for D13, and keep the GND wire next to it. If it stays, this strip needs a part between the board and the strip that we do not have in this guide. |
| Red shows as green and green as red | The strip is another kind than WS2812B. The program does not handle that yet. |
| The far end of the strip is dimmer or more red | The thin copper of the strip loses voltage on the way. Lower the brightness, or use fewer lights. |
| The page says "Dimmed to" a part of what you asked | The strip would take more than the limit, so every light is dimmed by the same part. With power through the board that is right. See "More light" below. |
| The board starts again when the light goes on | The charger is too weak or the cable too thin. Use a charger of 2 A and a short, thick cable. |
| The wake-up light did not come | The board lost power in the night and has no internet, so it did not know the time. Or the day is not ticked. Open the page: it says what the board's clock shows. |
| The small light on the board blinks fast | The part of the chip that makes the signal did not start. Send status. Start the board again. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The rules for colour, power, the wake-up light and the signal | Passed | 266 checks on a computer: more on the slider is never less light, the power limit holds for 3,000 random strips and does not dim much more than needed, the signal for 200 random strips reads back as the same colours in the order green, red, blue with pulse lengths inside what the data sheet allows, the day of the week is right for five known moments, and the morning light only grows |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: on, off, a colour, a look, the sleep timer and the wake-up form send the right request, none is sent without the key, the slider sends once when the finger stops, the phone gives the board its time, and the page says when the light is dimmed, when the clock is not set and when it is morning |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On a real board with a real strip | Open | Not done yet |
| The power the strip really takes, with a meter | Open | Not done yet |
| A week of wake-up lights | Open | Not done yet |
| A strip on its own power supply | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/glow_strip/glow_strip.ino](firmware/glow_strip/glow_strip.ino) | The program for the board |
| [firmware/glow_strip/config.h](firmware/glow_strip/config.h) | The pin, the number of lights and the power limit |
| [firmware/glow_strip/glow_logic.h](firmware/glow_strip/glow_logic.h) | The rules: colour, the power limit, the wake-up light, and the pulses on the wire |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_glow.cpp](test/test_glow.cpp) | 266 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |
| [WS2812B strip, 5 m, 30 lights a metre](https://store.roboticsbd.com/led-laser-module/3860-5m-addressable-rgb-led-strip-ws2812b-30-per-meter-white-strip-weatherproof-robotics-bangladesh.html) | Tk 1,895 | RoboticsBD, Bangladesh |
| [Jumper wires, socket to pin, 20 pieces](https://store.roboticsbd.com/cables-wire/2640-male-to-female-jumper-wires-20-pcs-20cm-robotics-bangladesh.html) | Tk 55 | RoboticsBD, Bangladesh |

## Sources

- [WLED](https://kno.wled.ge/): The idea: a light strip on a cheap board with a page of its own. No code was taken from it. It does far more
- [Worldsemi, WS2812B data sheet](https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf): The length of the pulses, the order green, red, blue, and the voltage the data wire should have
- [Adafruit, powering NeoPixels](https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels): About 60 mA for one light at full white
- [ESP-IDF, remote control transceiver](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/peripherals/rmt.html): The part of the chip that makes the exact pulses
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
