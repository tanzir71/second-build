# Luck Miner

Mines Bitcoin on its own, as a lottery ticket that costs a few taka of electricity a year. It shows its true odds, which are close to zero.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Its light is on. A phone next to it shows a page called Luck Miner that says 41,280 tries a second, and below it: shares taken 1, best try 2.4, and one block takes about 444,000 million years.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $4 to $7 for the board. The cable and the charger are in a drawer. Time: half an hour. Version 0.1. No soldering.

## Why

Bitcoin gives a prize to whoever finds a number that makes a block's hash small enough. Big farms make millions of millions of tries a second. A small board makes some tens of thousands. Still, every try has the same chance, so a board can win. It is a lottery ticket that never runs out.

It is also the clearest way to see how mining works. The whole job is here in one file you can read: get the work from a pool, build the 80 bytes of a block header, hash them twice, look at the result, try the next number.

Small miners like this are sold ready-made, and the best known program for them, NerdMiner, is free. Ours is a plain Arduino sketch with no library to add, and its rules are checked on a computer against real blocks.

## What it does

- Joins a solo pool: one that pays the whole prize of a block to the address of whoever finds it.
- Tries numbers on both halves of the chip, day and night.
- Shows on its page how many tries it makes a second, and how long one block would take on average at that speed.
- Shows the best try so far, and counts the shares the pool took. A share is a try good enough to prove to the pool that the board works.
- Takes a Bitcoin address over the USB cable and checks its built-in check digits, so a typing mistake is caught.
- Comes back on its own after a power cut, or when the Wi-Fi or the pool was away.
- Works with any pool that speaks the usual mining language, Stratum version 1. You change the pool over USB.

## What it cannot do

- It will almost surely never win. On 23 December 2026 a block needed about 135 million million times more luck than the easiest block ever. At 40,000 tries a second, one block takes about 460 thousand million years on average.
- The speed has not been measured on a real board. Nobody has run it on a real board yet.
- A share pays nothing. Only a whole block pays, and then the pool keeps a small part. Read the pool's own page for its terms.
- The two pools we tried both set a share at difficulty 1. At that level a board finds one about once a day, so the count stays at zero for a long time. The best try so far moves sooner.
- It uses the chip's processor only. Programs that use the chip's built-in hashing hardware are faster.
- It does not check that the work the pool hands out is honest. A dishonest pool could let you mine for it. Use a pool that many people know.
- It needs the internet all the time. With none, it waits and tries again.
- The page is in English only so far.

## Safety

- Give it an address only. Never type a private key or seed words into this board, the Serial Monitor, or any page. Nothing here needs them.
- The pool sees your Bitcoin address and your internet address, and pools show the miners of an address to anyone who looks it up. Use an address you do not mind showing.
- Rules about cryptocurrency differ from country to country. Check the rules where you live before you run it.
- The chip works all the time and gets warm. Keep the board in the open air, not under paper or cloth, and not in a closed box in the sun.
- Use a charger and a cable in good condition. The board runs on 5 volts and is safe to touch.
- The board has bare metal pins. Keep it off metal and away from water. A small plastic box with a hole for the cable is enough.
- Your Wi-Fi password is kept inside the board, and it is not hidden there. Before you give the board away, send wifi over USB and type an empty name.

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
2. Open firmware/luck_miner/luck_miner.ino, pick "ESP32 Dev Module" and press Upload.
3. Open the Serial Monitor at 115200, with line ending "New Line". Type: status

![The three things you need, side by side: a phone charger, a short USB cable and an ESP32 board.](images/exploded.webp)

**Check:** It answers "Wi-Fi: not set" and "now: waiting for Wi-Fi". The small light on the board blinks slowly.

Upload fails: hold the BOOT button on the board while it says Connecting. Try another USB cable: many only charge.

### 2. Give it your home Wi-Fi

About 5 minutes.

1. In the Serial Monitor type: wifi
2. Type the name of your Wi-Fi, then its password. The board starts again.
3. Type: status

**Check:** It says "Wi-Fi: joined" and gives the address of its page. Then it says "now: no Bitcoin address yet".

It says "NOT joined": check the name and the password. Capital letters matter. The board uses 2.4 GHz Wi-Fi only, not 5 GHz.

### 3. Give it a Bitcoin address

About 5 minutes.

1. Open your own Bitcoin wallet and choose Receive. Copy the address it shows. It starts with 1, 3 or bc1.
2. In the Serial Monitor type: address, a space, and the address. For example: address bc1q…
3. Read the address the board shows against the one in your wallet, letter by letter.
4. Wait ten seconds and type: status

**Check:** It says "Saved", and status says "now: mining" with a speed that is not zero.

"Not saved": a letter is wrong or missing. Copy the address again. "The pool refused the address": that pool does not take this kind of address. Try an address that starts with bc1q.

### 4. Watch it work

About 3 minutes.

1. On a phone on the same Wi-Fi, open http://luckminer.local or the number that status showed.
2. Plug the board into a charger near your router and leave it.

![A small ESP32 board on a short USB cable that runs to a white phone charger. Its light is on. A phone next to it shows a page called Luck Miner that says 41,280 tries a second, and below it: shares taken 1, best try 2.4, and one block takes about 444,000 million years.](images/hero.webp)

**Check:** The page shows tries a second, and how many years one block would take. The best try so far goes up now and then.

It says "No answer from the pool": the Wi-Fi has no internet, or the pool is down. The board tries again on its own, at most two minutes apart.

## The commands over USB

status shows the Wi-Fi, the pool, the address, the speed and the shares.

address and a Bitcoin address saves where a prize would go. address alone removes it and stops the mining.

pool, a name and a port changes the pool. For example: pool solo.ckpool.org 3333

wifi asks for the name and password of your Wi-Fi. restart starts the board again.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## How the odds are worked out

A block at difficulty 1 needs about 4,295 million tries on average. Today's difficulty multiplies that. The page divides the result by the board's own measured speed.

On 23 December 2026 the difficulty was 134.7 million million. All the miners in the world together find one block every ten minutes.

Running for longer does not add up to a win. Every try is a fresh draw with the same tiny chance.

## What it costs to run

We expect the board to take about one watt. That is about 9 units of electricity in a year. It has not been measured.

## The pools we tried

On 23 December 2026, public-pool.io on port 21496 and solo.ckpool.org on port 3333 both let this program in. Both set a share at difficulty 1, though the board asks for an easier one.

A third pool made for small miners lets in only the programs it knows by name. It refused ours, and we did not make ours pretend to be another program.

We run none of these pools and cannot promise that they stay up or stay honest.

## Try the page with no board

On a computer with Node, run: node tools/mock.mjs

Then open http://localhost:8047 and pick luck-miner. It shows a board that has mined for ten hours.

## Problems

| What you see | What to do |
| --- | --- |
| luckminer.local does not open | Not every phone finds names that end in .local. Use the number that status shows. |
| The page says "No answer from the board" | The phone and the board are not on the same Wi-Fi, or the board has no power. Many routers have a guest Wi-Fi that keeps devices apart: use the main one for both. |
| Shares the pool took stays at 0 | That is normal for the first day. At difficulty 1 a share comes about once a day, sometimes after three. Look at "Best try so far": if it grows, the board is working. |
| Shares it refused goes up | A share that arrives just after the pool handed out new work is refused. One now and then is normal. If every share is refused, tell us in an issue with the name of the pool. |
| The speed is half of what you expected | Set HASH_ON_BOTH_CORES to 1 in config.h. A weak charger or a long thin cable can also slow the chip down or restart it. |
| The board restarts every few minutes | The power dips. Use another charger and a short cable. |
| The page opens slowly | The chip is busy on purpose. A page can take a second or two. |
| You want to stop | Type address with nothing after it. The board forgets the address and stops mining. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The hash, the block header and the address check | Passed | 196 checks on a computer: the examples of the SHA-256 standard, the first block of Bitcoin and block 125,552 give their known hashes, the example job in the description of Stratum gives a good share, 300,000 tries the quick way match the slow way, and one wrong letter in an address is always caught |
| Lines from a pool, whole and damaged | Passed | In the same checks: 200,000 damaged copies of a job and 200,000 lines of noise are read or refused, and never crash the reader |
| A share made by these rules, given to a real pool | Passed | On a computer on 23 December 2026: the same rules made a share of difficulty 2.4 from live work of public-pool.io, and the pool took it |
| The page, against a pretend board | Passed | In a browser at phone width, with made-up answers from tools/mock.mjs: mining, no address yet, and no answer from the pool |
| The firmware compiles | Passed | For ESP32 Dev Module, with version 2.0.17 of the esp32 core |
| On a real board: tries a second, and a share the pool takes | Open | Not done yet |
| A week without stopping | Open | Not done yet |
| With version 3 of the esp32 core | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [firmware/luck_miner/luck_miner.ino](firmware/luck_miner/luck_miner.ino) | The program for the board |
| [firmware/luck_miner/config.h](firmware/luck_miner/config.h) | The pool, the name of the board, and one or both halves of the chip |
| [firmware/luck_miner/miner_logic.h](firmware/luck_miner/miner_logic.h) | The rules: the hash, the pool's messages, the block header, the address check |
| [page/index.html](page/index.html) | The page, before it is packed into the program |
| [test/test_miner.cpp](test/test_miner.cpp) | 196 checks of the rules |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [ESP32 DevKit, 30 pins](https://store.roboticsbd.com/development-boards/948-esp32-esp-32s-30p-nodemcu-development-board-wireless-wifi-robotics-bangladesh.html) | Tk 480 | RoboticsBD, Bangladesh |

## Sources

- [Bitcoin wiki, Stratum mining protocol](https://en.bitcoin.it/wiki/Stratum_mining_protocol): The messages between a miner and a pool, and the example job our checks use
- [Bitcoin wiki, block hashing algorithm](https://en.bitcoin.it/wiki/Block_hashing_algorithm): The 80 bytes of a block header, and block 125,552 as an example
- [Bitcoin wiki, difficulty](https://en.bitcoin.it/wiki/Difficulty): How difficulty is worked out from a hash and from the bits of a block
- [NIST, Secure Hash Standard](https://csrc.nist.gov/pubs/fips/180-4/upd1/final): SHA-256
- [BIP 173 and BIP 350, Bitcoin addresses that start with bc1](https://github.com/bitcoin/bips/blob/master/bip-0173.mediawiki): The check digits of an address
- [NerdMiner](https://github.com/BitMaker-hub/NerdMiner_v2): The idea: a small board that mines alone, for the luck of it. No code was taken from it
- [Public Pool](https://github.com/benjamin-wilson/public-pool): The open solo pool the board uses unless you change it
- [Arduino core for the ESP32, Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html): Joining a Wi-Fi, and making one
- [Arduino core for the ESP32, Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/preferences.html): Saving values that are still there after a power cut

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
