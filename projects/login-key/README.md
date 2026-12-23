# Login Key

A second step for logging in to websites, from a Raspberry Pi Pico alone. You press its button after your password. It stops someone far away, not someone who holds the board.

![A Raspberry Pi Pico on a USB cable next to a laptop. The laptop shows a login page that says: One more step. Use your security key. Press the button on the key. A green ring on the Pico marks its white button.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable is in a drawer. Time: 10 minutes. Version 0.1. No soldering.

## Why

A password alone gets stolen: on a fake copy of a login page, or in a leak at the website. A security key is a second step that a fake page cannot use. The key signs only for the real address.

A bought key costs $25 or more, and many shops do not have one. A Pico costs about $6.

PicoKeys showed that a Pico can do this. Ours is a small one that you can read in an evening: one file of rules, and every rule has a check. It is not as strong as a bought key. The limits say exactly where.

## What it does

- Shows up as a security key over USB. Windows, Linux and macOS need no driver, and browsers find it by themselves.
- Makes a new pair of keys for every website, and proves to the website that it holds them.
- Signs a login only after you press the white button, and only for the website the keys were made for. A fake copy of a login page gets nothing.
- Keeps nothing for each website. The website keeps a sealed handle and shows it at every login, so there is no limit on how many websites you add.
- Tells websites nothing that links two of your accounts. Every registration gets its own certificate, signed by itself.
- Counts logins, so a website can notice a copy. The count holds through a power cut at any moment.
- Tests its own arithmetic at every start, against an answer from a public standard. If the answer is wrong, it refuses to work.
- Blinks its light while a website waits for your press.
- Erases itself when you type wipe and confirm with the button.

## What it cannot do

- Nobody has run it on a real board yet. No browser and no website has seen it.
- Whoever holds the board can copy it. The secret sits in the Pico's flash with no lock on it, and that flash can be read over USB in a minute. A bought key has a chip that keeps its secret in. So this guards you against someone far away who has your password. It does not guard you against someone who can take the board for a few minutes.
- The older kind of key only, called FIDO U2F. It is a second step after a password. It cannot be a passkey and it has no PIN. A website that asks for the newer kind (FIDO2) will refuse it.
- Not certified by the FIDO Alliance. A website or a company that takes certified keys only will refuse it.
- Nobody outside this project has reviewed the code. For an account that matters, buy a key.
- The random numbers come from the Pico's own noise, mixed by mbedTLS. Nobody has measured how good they are on this board.
- The file you drag onto the board was built by us from the code next to it. If you would rather not trust a file, build it yourself. The notes say how.
- The white button is also the one that starts upload mode. Hold it while you plug in, and the Pico shows up as a drive. Nothing is lost then.
- For the first Pico (RP2040). Not tried on a Pico W. A Pico 2 has another chip and needs another build.

## Safety

- Keep another way in to every account: backup codes on paper, or an authenticator app. A board can break or get lost.
- Do not make it the only guard of an account that matters to you, such as money or your main mail. Read the limits first.
- If the board was lost, or out of your hands for a while, take the key off your accounts. Whoever had it may have copied it.
- Before you give the board away, erase it with wipe. The notes say how.
- The board has bare metal on both sides. Keep it off metal and away from water.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| Raspberry Pi Pico | 1 | $4 to $7 | The first Pico, with the RP2040 chip. With pins or without: this project uses none of them. | A Pico W, which should work without its light. We have not tried one. |

### From a drawer

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| Micro USB cable | 1 | $0 to $2 | It has to carry data. Many cables only charge. |  |

Tools: A computer with a USB socket and a web browser, no program to install.

## Build

### 1. Put the program on the board

About 5 minutes.

1. Open the Files page of this project and download login_key.uf2.
2. Hold down the white button on the Pico. Keep holding, and plug the cable into your computer. Then let go.
3. A drive named RPI-RP2 shows up, like a USB stick.
4. Drag login_key.uf2 onto that drive.

![The one thing to buy and the one from a drawer, side by side: a short USB cable, and a Raspberry Pi Pico.](images/exploded.webp)

**Check:** The drive goes away by itself. The light on the Pico stays dark.

No drive shows up: the cable only charges, or the button was not down when the cable went in. The light flickers fast and does not stop: the key found a fault in itself. See the problems page.

### 2. Try it on a test website

About 5 minutes.

1. Open https://webauthn.io in Chrome, Edge or Firefox. It is a public test page. Nothing there is a real account.
2. Type any name and press Register.
3. The browser asks for a security key. If it offers a phone or this computer first, choose the security key, or USB.
4. The light on the Pico blinks. Press the white button once.
5. Now press Authenticate, and press the white button again when the light blinks.

![A Raspberry Pi Pico on a USB cable next to a laptop. The laptop shows a login page that says: One more step. Use your security key. Press the button on the key. A green ring on the Pico marks its white button.](images/hero.webp)

**Check:** The page says the registration worked, and then that you are logged in.

The browser asks for a PIN, or says the key cannot be used: open Advanced Settings on that page, set User Verification and Discoverable Credential to Discouraged, and try again. The light never blinks: see the problems page.

### 3. Add it to a real account

About 10 minutes.

1. Read the limits of this project first. Then pick an account that already has another second step, such as an authenticator app or backup codes.
2. In the security settings of that account, look for "Security key" or "Two-step verification", and choose to add a security key.
3. When the browser asks, press the white button while the light blinks.
4. Log out, and log in again to try it.

**Check:** After your password, the website asks for the key. The light blinks, you press the button, and you are in.

The website wants a PIN, or says the key cannot hold a passkey: that website needs the newer kind of key. This one will not work there.

## What the key keeps, and what a website gets

The key keeps one secret: 32 random bytes, made on its first start.

For a new website it makes 32 more random bytes. The private key for that website is worked out from the secret, the name of the website and those bytes.

The website keeps those bytes with a seal on them. This is the handle. It shows the handle at every login, the key checks the seal, and works out the same private key again.

So the key stores nothing for each website, and a handle is of no use to any other website or any other key.

## status and wipe

The Pico is also a serial port. Open it with the Serial Monitor of the Arduino IDE, or with any terminal program, with line ending "New Line".

status shows the result of the tests at the start, and how many logins the key has counted.

wipe erases the secret and the count, after you press the white button within ten seconds. Every website you added the key to stops knowing it. The key makes a new secret at once.

## Build it yourself

In the Arduino IDE, add "Arduino Mbed OS RP2040 Boards" in Boards Manager and pick the board "Raspberry Pi Pico". Open firmware/login_key/login_key.ino and press Upload. For the first upload, hold the white button while you plug in.

With PlatformIO: platform raspberrypi, board pico, framework arduino.

The file in Files was built with PlatformIO, platform raspberrypi 1.20.0, Arduino Mbed OS core 4.6.0. Its SHA-256 is 8c85e8ee62fa079e82f3b83465da773973c2e29a516d234fb182d98bdbb34e5d.

## Where it sits in the flash

The key uses the last three blocks of 4 KB of the Pico's flash: one for the secret and two for the count.

The count uses up one bit for each login. A block lasts 30,720 logins before it is erased, so the flash does not wear out.

Raspberry Pi has a file named flash_nuke.uf2. Dragged onto the drive like the program, it erases the whole flash, the secret too.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Problems

| What you see | What to do |
| --- | --- |
| The drive RPI-RP2 does not show up | Hold the white button down before the cable goes in, and let go after. Try another cable: many only charge. |
| The light flickers fast and does not stop | The key found a fault in itself and refuses to work. Open its serial port and type status to see which test failed. Then tell us in an issue. |
| The browser finds no key | Unplug it and plug it in again, with no button held. On an old Linux, install the package libu2f-udev, which lets browsers reach security keys. |
| The light blinks, you press, and nothing happens | Press the white button once and let go. A press from before the light blinked does not count, and a press is good for three seconds. |
| The website asks for a PIN, or for a passkey | It wants the newer kind of key (FIDO2). This key is the older kind and cannot do that. |
| The Pico shows up as a drive again | The white button was down while the cable went in. Unplug it and plug it in again. Your registrations are still there. |
| Windows shows a serial port too | That is right. It is the port for status and wipe. |
| You put a newer program on the board. Are the registrations gone? | No. The secret sits at the far end of the flash, and a program does not reach it. Only wipe erases it. |
| The board broke or got lost | Log in with your other way in. Then take the key off every account you added it to. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The rules: the messages over USB, the commands, the secret and the count | Passed | 711 checks on a computer with a pretend board. Among them: messages in parts, out of order, from two programs at once and never finished; one press gives one answer, and a press with nobody asking gives none; a handle is refused when it was changed or belongs to another website; the count comes back after a restart and through 70,000 logins; the power is cut in the middle of 864 flash writes and erases, and the count never goes back; 40,000 random messages sign nothing |
| A pretend website, with real signatures | Passed | 2,285 checks in Python. The same rules run as a program, and a script plays the browser and the website. It reads every certificate with a strict reader, verifies every signature on the curve P-256, works out the private key a second way, and checks that 42 websites get 42 different keys |
| The known answer the board tests itself with | Passed | The same script confirms it against RFC 6979: the public key belongs to the private key, and the signature is the one the standard gives |
| The firmware compiles, and the file to drag is well formed | Passed | For the Raspberry Pi Pico, with version 4.6.0 of the Arduino Mbed OS core. login_key.uf2 is that build. We checked that it is a UF2 file for the RP2040, that it holds the same bytes as the build, that it ends 1,911 KB before the key's own blocks, and that the button is read from RAM |
| On a real Pico: does the arithmetic test pass at the start? | Open | Not done yet |
| A browser registers it and logs in, on the test website | Open | Not done yet |
| A real account takes it as a second step | Open | Not done yet |
| Windows, Linux and macOS each find it with no driver | Open | Not done yet |
| How long a registration and a login take | Open | Not done yet |
| A thousand logins on real flash, with the cable pulled in between | Open | Not done yet |
| A Pico W | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/login_key.uf2](firmware/login_key.uf2) | The program, ready to drag onto the board. Built from the three files below |
| [firmware/login_key/login_key.ino](firmware/login_key/login_key.ino) | The program for the board |
| [firmware/login_key/config.h](firmware/login_key/config.h) | The light and two timings |
| [firmware/login_key/key_logic.h](firmware/login_key/key_logic.h) | The rules: messages over USB, the commands of a security key, the secret and the count |
| [test/test_key.cpp](test/test_key.cpp) | The checks of the rules, with a pretend board |
| [test/sim_key.cpp](test/sim_key.cpp) | The rules as a program on a computer |
| [test/test_site.py](test/test_site.py) | A pretend website that checks every signature for real |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [Raspberry Pi Pico](https://techshopbd.com/product/raspberry-pi-pico) | Tk 840 | TechShop BD, Bangladesh |

## Sources

- [FIDO U2F, the raw messages, version 1.2](https://fidoalliance.org/specs/fido-u2f-v1.2-ps-20170411/fido-u2f-raw-message-formats-v1.2-ps-20170411.html): What a key is asked, what it answers, and what it signs. The code is our own
- [FIDO U2F over USB (HID), version 1.2](https://fidoalliance.org/specs/fido-u2f-v1.2-ps-20170411/fido-u2f-hid-protocol-v1.2-ps-20170411.html): How messages are cut into parts of 64 bytes, and the errors
- [PicoKeys](https://www.picokeys.com/): The idea: a Pico as a security key. No code was taken from it
- [Yubico: how a key keeps nothing for each website](https://developers.yubico.com/U2F/Protocol_details/Key_generation.html): The idea of the sealed handle: the private key is made again from one secret
- [RFC 6979: signatures that need no random number](https://www.rfc-editor.org/rfc/rfc6979): How the board signs, and the known answer it tests itself with
- [Raspberry Pi Pico data sheet](https://datasheets.raspberrypi.com/pico/pico-datasheet.pdf): The board, the white button and the drive it shows
- [Raspberry Pi RP2040 data sheet](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf): Reading a button that shares a pin with the flash
- [Mbed OS: FlashIAP](https://os.mbed.com/docs/mbed-os/v6.16/apis/flashiap.html): Writing the secret and the count to flash
- [Arduino core for Mbed OS boards](https://github.com/arduino/ArduinoCore-mbed): The core the program is built on, with mbedTLS for the curve arithmetic
- [webauthn.io, a test page by Duo Labs](https://webauthn.io/): The test website in the build steps

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
