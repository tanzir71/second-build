# Ad Stop

Stops ads and trackers on every phone, TV and computer in your home. One small board answers their name look-ups.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Behind it stands a Wi-Fi router. A phone shows a page that says: Stopping ads, with a bar for each of the last hours and a list of stopped names with an Allow button next to each.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: one hour. Version 0.1. No soldering.

## Why

Ads and trackers are not only in a browser. They are in phone apps, on a smart TV and in games, where you cannot add a blocker.

Before a device opens anything, it asks: what is the number of this name? Whoever answers that question can say "nowhere" for the names of advertising services. This is how Pi-hole works. Pi-hole needs a Raspberry Pi, a memory card and some Linux.

Ad Stop does the same on one ESP32 board for Tk 480. It is smaller than Pi-hole and can do less. It does the one thing that matters: it answers names, and it stops the ones on a list.

## What it does

- Answers the name look-ups (DNS) of every device that you point at it. You can point one phone at it, or the whole home through the router.
- Stops names on three lists. A short list of 137 well-known advertising and tracking services is inside the program. A big public list of about 92,000 names is fetched by the board. Your own list is typed on the page.
- Fetches the big list again every week. The old one works until the new one is complete, so a power cut in the middle does no harm.
- A name that you allow always passes, whatever the lists say.
- Pauses for 5 or 30 minutes from the page, for the moment a site does not work.
- Shows how many questions it got and how many it stopped, for each of the last 24 hours.
- "Try a name" says what happens to a name, and which list is the reason.
- Shows the last 30 stopped and the last 30 passed names, with a button next to each to allow it or to stop it. This needs the key, and you can switch it off.
- Passes every other question to a DNS service and hands the answer back. It has two services and moves to the second when the first loses three questions in a row.
- Tells Firefox and iPhones to keep using it. They ask for three special names to find out whether they may go round the DNS server of a home.
- Changes need a six-digit key that the board shows only over USB.

## What it cannot do

- Ads inside YouTube, Facebook and Instagram stay. They come from the same names as the videos and the posts, so a name list cannot tell them apart.
- An app or a device that brings its own encrypted DNS goes round it. Examples: a browser with "secure DNS" set to a company, Android with a name typed under "Private DNS", and some smart TVs.
- When the board is off, the devices that use it cannot look up any name. It looks as if the internet is down. Step 6 says how to go back.
- It answers over IPv4 only. If your provider gives your home IPv6, your router may hand out a second DNS server of its own, and devices may use that one.
- The DNS service you choose sees which names your home asks for, as your provider does now. The questions are not encrypted on the way.
- It keeps no answers. Every question goes out to the service, so a look-up takes as long as the service takes, plus the hop over your Wi-Fi.
- It has no DNS over TCP. An answer longer than 1232 bytes arrives cut off. For a home that is rare.
- It holds 48 questions at a time while it waits for answers. When more come in at once, the oldest is dropped, and the device asks again.
- The big list has room for 134,400 names. From a longer list the rest is left out, and the page says how many.
- On the big list a name counts only exactly as it is written. On the short list and on your own lists, a name covers every name under it.
- When it fetches the list, it does not check who it is talking to. Someone who sits between the board and the internet could hand it a false list. That can stop real sites or let ads through. It cannot send you to a false site, because a stopped name always gets the answer "nowhere".
- It believes an answer that comes from the address of the DNS service, to its own port, with the right number out of 65,536. It does not check DNSSEC. Most home routers do the same.
- For a few seconds at the start of a list download, names wait. That is once a week.
- The counts and the last names are in memory. They are gone when the board starts again. The lists and the settings are kept.
- It is not a filter for children and not a shield against harmful sites. It stops the names on the list and nothing else.
- The page is in English only so far.
- Nobody has run it on a real board yet.

## Safety

- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.
- The key is six digits and the page is not encrypted. It stops family and guests from changing the list by mistake. It is not a lock against someone who attacks your Wi-Fi.
- Every device that uses it depends on it. Try it with one phone for a few days before you put it in the router.
- Tell the people you live with. With the key, the page shows the last names that the home looked up. It does not show which device asked. If they do not want that, untick "Keep the last names".
- Use it on your own network only.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| ESP32 DevKit board, 30 pins | 1 | $4 to $7 | The cheapest ESP32 board with a USB socket. Pins fitted or not: this project uses none of them. | Any other board with the plain ESP32 chip, such as the 38 pin one. |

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
2. In the Tools menu, leave Partition Scheme at "Default 4MB with spiffs". The big list is kept in the part called spiffs.
3. Open firmware/ad_stop/ad_stop.ino, pick "ESP32 Dev Module" and press Upload.
4. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set", shows "key for changes" with six digits, and says "short list: 137 names. big list: 0 names". Write the key down. The small light blinks.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined", gives the address of its page, and says "The DNS server for your devices" with the same address. Write that address down.

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Wait for the big list

About 5 minutes.

1. The board fetches the list by itself, 20 seconds after it has joined. It takes a minute or two.
2. On a phone on the same Wi-Fi, open the address that status shows.
3. Look under "The lists".

![A small ESP32 board on a short USB cable that runs to a white phone charger. Behind it stands a Wi-Fi router. A phone shows a page that says: Stopping ads, with a bar for each of the last hours and a list of stopped names with an Allow button next to each.](images/hero.webp)

**Check:** It says "Big list:" with about 92,000 names, and "Short list in the program: 137 names". The small light on the board is off.

It says "No answer from the address of the list": the board had no internet at that moment. Type the key at the bottom of the page and press "Fetch it now". If that fails each time, your provider may close that address. Put the address of another list in the box.

### 4. Try it with one device

About 10 minutes.

1. Pick one device and give it the board's address as its only DNS server.
2. iPhone: Settings, Wi-Fi, the (i) next to your network, Configure DNS, Manual. Remove the servers that are there and add the board's address.
3. Windows: Settings, Network and internet, Wi-Fi, your network, DNS server assignment, Edit, Manual, IPv4. Type the board's address as the preferred DNS.
4. Android asks for every number of the network when you do this. It is easier to try with another device, or to go on to step 6.
5. Open a news site on that device. Then look at the board's page.
6. Under "Try a name" type doubleclick.net and press "What happens to it?".

**Check:** The page counts questions, and some of them are stopped. For doubleclick.net it says "Stopped: it is on the short list in the program." The news site still opens, with fewer ads.

Nothing opens on the device: the address is typed wrong, or the device is on another Wi-Fi than the board. Set its DNS back to Automatic and start again. The count stays at zero: the device still uses another DNS server. Switch its Wi-Fi off and on.

### 5. Give the board a fixed address

About 10 minutes.

1. Open the page of your router. Its address and password are often on a sticker under it.
2. Look for the list of connected devices and for "address reservation" or "static lease", often under LAN or DHCP.
3. Bind the device called adstop to the address it has now, and save.

**Check:** Switch the router off and on. When the board is back, status shows the same address as before.

Your router has no such setting: the board mostly gets the same address again anyway. When it does not, the top of the board's page says that its address has changed.

### 6. Give it the whole home

About 10 minutes.

1. Use it on one device for a few days first.
2. In the router, in the DHCP settings, find "DNS server". Put the board's address as the first one and save.
3. Leave the second one empty. With a second server the home keeps working when the board is off, but devices use the second one whenever they like, and ads come back. That choice is yours.
4. Switch the Wi-Fi off and on, on each device. They learn the new DNS server when they join.
5. To go back at any time: take the address out of the router again.

**Check:** The count on the page rises faster, and names from other devices show up under "The last names".

The router has no DNS server in its DHCP settings: some routers from providers have none. Set it on each device as in step 4. A DNS setting under Internet or WAN often works too: then the router asks the board for everybody.

### 7. When a site does not work

About 5 minutes.

1. Press "Pause 5 minutes" and try the site again. A device may remember a stopped name for one more minute.
2. If it works now, press "Show them" under "The last names" and look at the stopped ones.
3. Press Allow next to the name that belongs to the site. Then press "Stop ads again".
4. Save the page to your phone's home screen.

**Check:** The site works with the board stopping ads again, and the name is under "You always allow".

## How it decides

Three special names come first. Browsers and iPhones ask for them, and the answer "no such name" tells them to keep using this DNS server. You can switch this off in config.h.

While it is paused, every other name passes.

Then your list of allowed names. A name on it passes, and so does every name under it.

Then your own list of stopped names, then the short list in the program, then the big list.

A name on no list goes to the DNS service.

A stopped name gets "0.0.0.0" for an address question, and "nothing of that kind" for every other question. The device may remember that for 60 seconds.

## Where the big list lives

The board does not keep the names. For each name it keeps a mark of 32 bits in a table in its flash. Where the mark sits comes from the name too. 92,000 names take 360 KB this way, and a look-up reads two or three marks.

Two names can get the same mark in the same place. Then a name that is not on the list is stopped. In the test, a million other names were tried against the full list and none was taken for a listed one.

The flash holds two tables. A new list is written into the one that is not in use, and it takes over only when it is complete.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## What the board keeps, and what it shows

Anyone on your Wi-Fi can open the page. Without the key it shows counts only, never a name.

With the key it shows the last 30 stopped and the last 30 passed names. It never keeps which device asked.

Untick "Keep the last names" and it keeps none.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick ad-stop. It shows a made-up day, with 17 in 100 questions stopped.

## Problems

| What you see | What to do |
| --- | --- |
| No site opens on any device | The board is off, or it has a new address. Give it power and look at status over USB. To go back at once, take the board's address out of the router's DNS setting, and switch the Wi-Fi off and on, on your device. |
| The page says that the board's address was different before | The router gave the board a new address, and your devices still ask the old one. Put the new address in the router, and bind the board to it as in step 5. |
| Ads still show in YouTube or Facebook | Those ads come from the same names as the videos and the posts. A name list cannot stop them. |
| Ads still show in a browser | Look in the browser's settings for "secure DNS" or "DNS over HTTPS" and switch it off, or set it to "use your current provider". On Android look at "Private DNS": Automatic is good, a typed name goes round the board. |
| The count stays at zero | No device asks the board. A device learns its DNS server when it joins the Wi-Fi: switch its Wi-Fi off and on. |
| A site or an app does not work | See step 7. Shops, banks and links in emails sometimes go through a name that is on the list. Allow that one name. |
| It says "No big list yet" | The download failed, and the red line says why. The short list works meanwhile. The board tries again every half hour. "Fetch it now" tries at once. |
| It says that an address gave only a few names, and that it is not a list | The address opens a web page about the list, not the list. Use the address of the raw text file. |
| It says that names of the list did not fit | The list is longer than 134,400 names. The first ones are in use. Pick a shorter list. |
| It says "No room for the big list" | The program was put on the board with another Partition Scheme. Set it to "Default 4MB with spiffs" in the Tools menu and upload again. |
| The small light stays on | On means that the big list is not at work: it is paused, not there yet, or a new one is coming in. Blinking means no Wi-Fi. Off means all is well. |
| Names are slow for a moment | The board is starting to fetch a list. That takes a few seconds, once a week. |
| The numbers are back at zero | The board has started again, after a power cut. The counts are in memory. The lists are kept. |
| It says "Wrong key" | The key is the six digits that status shows over USB. It is made once, on the first start, and does not change. |
| adstop.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The rules | Passed | 547 checks on a computer: reading a question, the answer for a stopped name, the three lists and their order, the public list formats, the store in flash with 92,000 names and a power cut at every point, the waiting questions, the change of service, and a list that comes in pieces |
| The same rules with real network packets | Passed | A program for the computer runs the same rules file on a real port. A test plays the two DNS services and asks 226 checks: stopped and passed names, a silent service, answers from the wrong address, and 300 packets of rubbish |
| With the real public list | Passed | On 23 December 2026 the list had 91,974 names, counted in two ways. 400 names picked from it were stopped. Eight well-known sites passed. Windows' own look-up tool read the answers the same way. 237 checks |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core. It fills 77 in 100 of the room for a program |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: a day of counts with its bars, the lists, the last names with their buttons, and no sideways scrolling |
| On a real board, with one phone | Open | Not done yet |
| Fetching the list on a real board | Open | Not done yet |
| A week as the DNS server of a home | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/ad_stop/ad_stop.ino](firmware/ad_stop/ad_stop.ino) | The program for the board |
| [firmware/ad_stop/config.h](firmware/ad_stop/config.h) | The DNS services, the address of the list, and how often it is fetched |
| [firmware/ad_stop/block_logic.h](firmware/ad_stop/block_logic.h) | The rules: reading a question, the lists, the answers, and the store in flash |
| [firmware/ad_stop/built_in.h](firmware/ad_stop/built_in.h) | The short list: 137 advertising and tracking services |
| [firmware/ad_stop/page.h](firmware/ad_stop/page.h) | The page, packed into the program. Made from page/index.html |
| [page/index.html](page/index.html) | The page a phone sees |
| [test/test_block.cpp](test/test_block.cpp) | 547 checks of the rules |
| [test/sim_dns.cpp](test/sim_dns.cpp) | The same rules as a program for a computer, on a real network port |
| [test/test_sim.py](test/test_sim.py) | Asks that program real questions, and plays the DNS services |
| [test/state.json](test/state.json) | What the pretend board answers |
| [test/api_mine.json](test/api_mine.json) | The last names of the pretend board |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Pi-hole](https://pi-hole.net/): The idea: stop ads for a whole home by answering its name look-ups
- [Pi-hole, the program](https://github.com/pi-hole/pi-hole): What a stopped answer looks like: 0.0.0.0
- [Steven Black, unified hosts file](https://github.com/StevenBlack/hosts): The big list the board fetches. MIT licence
- [RFC 1035, Domain names](https://www.rfc-editor.org/rfc/rfc1035): How a DNS question and its answer are laid out
- [DNS Flag Day 2020](https://www.dnsflagday.net/2020/): Why answers are kept to 1232 bytes
- [Mozilla, the canary domain](https://support.mozilla.org/en-US/kb/canary-domain-use-application-dnsnet): The name Firefox asks for before it goes round a home's DNS server
- [Apple, prepare your network for iCloud Private Relay](https://developer.apple.com/support/prepare-your-network-for-icloud-private-relay/): The two names an iPhone asks for
- [Espressif, SPI flash API](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/storage/spi_flash.html): Writing the big list into its part of the flash
- [Cloudflare, 1.1.1.1](https://developers.cloudflare.com/1.1.1.1/): The first DNS service in config.h
- [Quad9](https://quad9.net/): The second DNS service in config.h
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
