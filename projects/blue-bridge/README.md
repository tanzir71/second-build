# Blue Bridge

Hears your Bluetooth thermometers and door sensors and puts every reading on one page. No app, no account, no home server.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Its light is on. Behind it lie two small white thermometers whose screens read 23.5 and 31.1. Blue arcs run from them towards the board. A phone shows a page called Blue Bridge with 23.5 °C for the bedroom and 31.1 °C for the balcony.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $8 to $15 for the board and one thermometer. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

Small Bluetooth thermometers cost little and run a year on one coin cell. But each talks to its maker's phone app, only while you stand next to it, and often only with an account.

All of them shout their readings into the room every few seconds. One board that listens all day can put every sensor in the home on one page, for any phone, computer or program on your Wi-Fi.

Good programs for this exist: OpenMQTTGateway, and the Bluetooth proxy of ESPHome. Both are made to feed a home server. Ours is one plain Arduino sketch with no library to add. It works on its own, and the part that reads the sensors is checked on a computer.

## What it does

- Listens for sensors that speak BTHome version 2, an open format: temperature, humidity, doors and windows, motion, light, soil moisture, carbon dioxide.
- Reads the small Xiaomi thermometers that run the free firmware by pvvx or by atc1441.
- Shows up to 16 sensors on one page, each with its values, its battery, and how long ago it was heard.
- Lets you give every sensor a name, and hide the ones that are not yours.
- Gives the same readings as JSON, for your own programs.
- If you run an MQTT broker, sends every reading there too, and tells Home Assistant what each sensor is.
- Only listens. It never connects to a sensor, so it takes nothing from the sensor's battery.

## What it cannot do

- Nobody has run it on a real board yet. The reader was checked with messages we built from the published formats, not with a real sensor.
- A Xiaomi thermometer straight from the shop sends its readings locked. It needs the free firmware first. You put that on from a web page, with a phone or a computer that has Bluetooth. Sensors that speak BTHome as sold need nothing.
- A BTHome sensor with its encryption switched on is listed, but not read.
- It has not been tried with Home Assistant. The messages follow Home Assistant's published rules. A public test broker took our messages and gave them back unchanged.
- The page and the link to the broker are not encrypted. Use it on your home network only.
- Bluetooth reaches about one flat. Through two walls a sensor may be heard only now and then.
- A reading can be up to a minute old. The board listens one third of the time and leaves the rest of its one radio to the Wi-Fi.
- Readings are not kept. After a power cut the list fills again as the sensors are heard. Names and hidden sensors are kept.
- It needs the larger program layout, Huge APP, because Wi-Fi and Bluetooth together are big. The guide shows where to set it.
- The page is in English only so far.

## Safety

- It hears every sensor in reach that it can read, your neighbour's too. Hide the ones that are not yours.
- The broker's password is kept inside the board, and it is not hidden there. Make a user on the broker for this board only.
- Putting other firmware on a thermometer is your own risk. The page of that firmware says how to go back.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The key is six digits and the page is not encrypted. It stops family and guests from changing the list by mistake. It is not a lock against someone who attacks your Wi-Fi.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins | 1 | $4 to $7 | The cheapest ESP32 board with a USB socket. Pins fitted or not: this project uses none of them. | Any other board with the plain ESP32 chip, such as the 38 pin one. |
| Bluetooth thermometer: Xiaomi LYWSD03MMC, or any sensor that speaks BTHome | 1 or more | $4 to $8 | The Xiaomi one is a small white square with a screen, sold as "Mi temperature and humidity monitor 2". For other sensors, look for the word BTHome on the box or in the shop's text. | A Shelly BLU sensor for temperature, a door or motion. They speak BTHome as sold. |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| USB cable that fits the board | 1 | $0 to $2 | Most of these boards take micro USB. It has to carry data for the first step. Many cables only charge. |  |
| Phone charger, 5 V | 1 | $0 to $3 | Any old one. The board takes very little. | A USB socket on a power strip or on your router. |

Tools: A computer with the Arduino IDE, once, to put the program on the board, a phone to open the page.

## Build

### 1. Put the program on the board

About 15 minutes.

1. Install the Arduino IDE and add "esp32 by Espressif" in Boards Manager. No other library is needed.
2. Open firmware/blue_bridge/blue_bridge.ino and pick "ESP32 Dev Module".
3. In the Tools menu, set Partition Scheme to "Huge APP (3MB No OTA/1MB SPIFFS)". Then press Upload.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The four things you need, side by side: a phone charger, a short USB cable, an ESP32 board and a small square thermometer with a screen.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set" and "broker: none". The small light on the board blinks.

"Sketch too big": the Partition Scheme is still on its first setting. Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page. The small light stops blinking.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Get a sensor ready

About 10 minutes.

1. A sensor that speaks BTHome as sold: put its battery in. That is all.
2. A Xiaomi LYWSD03MMC: open the page of the free firmware by pvvx, in Chrome, on a phone or computer with Bluetooth. Follow its steps to put the firmware on. The link is under Sources.
3. In the settings of that firmware, the advertising type can be BTHome, Custom or atc1441. Not Mi.
4. Put the sensor within a few metres of the board. Wait a minute, then type in the Serial Monitor: list

**Check:** list shows one line for the sensor, with its temperature and how many seconds ago it was heard.

"No sensor heard yet": type status. If "Bluetooth messages heard" stays at 0, type restart. If it goes up, the board hears Bluetooth but not this sensor: check its battery, and that its messages are not locked.

### 4. Open the page and name the sensor

About 3 minutes.

1. On a phone on the same Wi-Fi, open http://bluebridge.local or the number that status showed.
2. Type the key that status showed into the field at the bottom of the page.
3. Tap "Name it" on the sensor and give it the name of its room.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Its light is on. Behind it lie two small white thermometers whose screens read 23.5 and 31.1. Blue arcs run from them towards the board. A phone shows a page called Blue Bridge with 23.5 °C for the bedroom and 31.1 °C for the balcony.](images/hero.webp)

**Check:** The page shows the sensor under its new name. "Heard" counts up and starts again every time the sensor sends.

You see sensors you do not know: they belong to a neighbour. Tap "Hide it" on each.

### 5. If you have a broker, send the readings on

About 5 minutes.

1. Skip this step if the words MQTT and broker mean nothing to you. The page works without it.
2. In the Serial Monitor type: mqtt, a space, and the name or number of your broker. If the broker asks for them, add the port, a user name and a password. For example: mqtt 192.168.0.20 1883 bridge secret
3. The board starts again. Wait a minute and type: status

**Check:** status says "broker: … connected". A program that listens to bluebridge/# on the broker gets one line for each sensor, at most every 30 seconds.

"REFUSED: wrong user name or password": type the mqtt line again with the right ones. "not connected": the board cannot reach the broker. Check its number and port, and that it takes connections from other devices.

## The commands over USB

status shows the Wi-Fi, the key, how many Bluetooth messages were heard, and the broker.

list shows every sensor with its address, name and last reading.

name, an address and a name gives a sensor a name. For example: name a4c138123456 Bedroom

hide and an address takes a sensor off the list for good. unhide brings all hidden sensors back.

mqtt, a broker, and if needed a port, a user name and a password sets the broker. mqtt off removes it.

wifi asks for the name and password of your Wi-Fi. restart starts the board again.

## For your own programs

http://bluebridge.local/api/state gives all sensors as JSON. Temperature, humidity and moisture are in hundredths: 2346 means 23.46. The field has tells which values a sensor really sends.

On a broker, each sensor has its own topic: bluebridge, a slash, and its address. The message is one line of JSON, for example {"t":23.46,"h":55.00,"b":90,"mv":2950,"rssi":-61}

The topic bluebridge/status says online, and the broker itself changes it to offline when the board is gone.

You can change the first part of the topics, and how often readings go out, in config.h.

## Which sensors work

Any sensor that sends BTHome version 2 without encryption.

The Xiaomi LYWSD03MMC and its relatives, after you put on the free firmware by pvvx or atc1441.

Not read: Xiaomi's own locked format, and sensors that only answer when a phone connects to them.

We did not look up what a thermometer costs in a shop in Bangladesh. The price in the parts list is what they cost online. Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick blue-bridge. It shows two thermometers and a door sensor.

## Problems

| What you see | What to do |
| --- | --- |
| bluebridge.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| A sensor is missing from the page | Type list over USB. If it is not there either, bring the sensor next to the board. A Xiaomi thermometer from the shop needs the free firmware first. |
| A card says "Encrypted" | That sensor has BTHome encryption switched on. Switch it off in the sensor's own app or settings page, or hide the sensor. |
| A sensor was heard hours ago | Its battery is low, or it is too far away. Move the board to the middle of the home. A sensor not heard for an hour can lose its place when the list of 16 is full. |
| You hid a sensor by mistake | Type unhide over USB. All hidden sensors come back as they are heard. Hide the others again. |
| The page says "The list is full" | More than 16 sensors are in reach. Hide the ones you do not need. |
| The page stops for a few seconds now and then | A broker is set but cannot be reached. The board tries every half minute and waits up to three seconds each time. Type mqtt off, or fix the broker. |
| Home Assistant shows the sensor as not there | It marks a sensor as gone when no reading came for 15 minutes, and all of them when the board is off. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| Reading the three sensor formats | Passed | 98 checks on a computer: the example message on the BTHome page gives 25.00 degrees and 50.55 percent, every kind of value we show is read, values we do not show are stepped over at their right length, messages that are cut off, locked or of another version are handled, and 300,000 messages of noise never break the reader or give a reading that makes no sense |
| The MQTT messages, byte by byte | Passed | In the same checks: hello, publish, ping and the broker's answer, against bytes written out by hand from the MQTT 3.1.1 standard |
| The same messages, given to a real broker | Passed | On a computer on 23 December 2026: a hello, one reading and a ping made by these rules went to the public test broker test.mosquitto.org. It answered the hello and the ping, and a second connection got the reading back unchanged |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: three sensors, no sensor, a locked sensor, a sensor with no temperature, a broker that says no, a full list, and no answer |
| The firmware compiles | Passed | For ESP32 Dev Module with the Huge APP layout, with version 2.0.17 of the esp32 core |
| On a real board: a real thermometer is heard | Open | Not done yet |
| Home Assistant finds the sensors by itself | Open | Not done yet |
| A week without stopping | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/blue_bridge/blue_bridge.ino](firmware/blue_bridge/blue_bridge.ino) | The program for the board |
| [firmware/blue_bridge/config.h](firmware/blue_bridge/config.h) | The first part of the topics, and how often readings go to the broker |
| [firmware/blue_bridge/bridge_logic.h](firmware/blue_bridge/bridge_logic.h) | The rules: reading the three formats, the list of sensors, the hidden ones |
| [firmware/blue_bridge/mqtt_small.h](firmware/blue_bridge/mqtt_small.h) | The four MQTT messages, written out by hand |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_bridge.cpp](test/test_bridge.cpp) | 98 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [BTHome, the format](https://bthome.io/format/): How a BTHome version 2 message is built, and the example our checks use
- [bthome-ble, by the Bluetooth-Devices project](https://github.com/Bluetooth-Devices/bthome-ble): The table of all BTHome values with their lengths, read on 23 December 2026. No code was taken
- [pvvx, free firmware for Xiaomi thermometers](https://github.com/pvvx/ATC_MiThermometer): Its "custom" message format. The page that puts the firmware on is https://pvvx.github.io/ATC_MiThermometer/TelinkMiFlasher.html
- [atc1441, the first free firmware for these thermometers](https://github.com/atc1441/ATC_MiThermometer): Its message format
- [OASIS, MQTT version 3.1.1](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html): The bytes of the four MQTT messages the board uses
- [Home Assistant, MQTT](https://www.home-assistant.io/integrations/mqtt/): How a device tells Home Assistant what it is
- [OpenMQTTGateway](https://github.com/1technophile/OpenMQTTGateway): The idea: one board that passes Bluetooth sensors on. No code was taken from it
- [ESPHome, Bluetooth proxy](https://esphome.io/components/bluetooth_proxy/): The same idea, made for Home Assistant. No code was taken from it
- [Arduino core for the ESP32, Bluetooth Low Energy](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/ble.html): Listening for Bluetooth messages without connecting
- [Espressif, RF coexistence](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/coexist.html): How Wi-Fi and Bluetooth share the one radio of the board
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
