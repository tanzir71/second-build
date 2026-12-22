# Dry Jar

Tells you if paddy or seed is dry enough to store. One small thermometer, a jar and a web page.

![A glass jar half full of paddy with its lid on. A small white thermometer with a screen lies on top of the grain. A phone next to the jar shows the words: Dry enough to store.](images/hero.webp)

Drawn by a program, not a photo.

**Build status: tested on a computer.** Nobody has built it on real hardware yet.

Cost: $7 to $8 for the thermometer. The jar and the salt are in your kitchen. Time: ten minutes, plus waiting. Version 0.1. No soldering.

## Why

Grain stored too wet goes mouldy. A grain moisture meter costs Tk 2,400 or more, so most people judge by biting a grain.

There is a cheaper way that seed labs use. Close some grain in a jar. After a while the air in the jar is as damp as the grain. Measure the air and you know the grain. Under 65 % humidity, mould does not grow.

A small thermometer with a humidity reading costs Tk 815 to 950 in Bangladesh. Dry Jar is the missing piece: a page that reads it, waits until the number has settled, and says dry enough or not yet in plain words. The software is the project. There is nothing to build.

## What it does

- Says "Dry enough to store", "Not yet" or "Too wet", in large letters.
- For paddy, also gives the water in the grain as a rough percentage.
- Knows when the reading has settled, so you do not decide too early.
- Reads the thermometer over Bluetooth, or you type the two numbers from its screen.
- Checks the thermometer against wet table salt, and corrects every later reading.
- Runs on the phone, keeps working with no internet, and sends nothing anywhere.

## What it cannot do

- The percentage is rough. It comes from measurements on one Malaysian paddy variety. Count on 1 or 2 points of error. The dry or not dry answer depends less on the variety.
- It cannot replace a buyer's meter. Do not use it to argue about a price.
- A cheap thermometer can be a few percent off. Do the salt check once.
- The grain has to cool in the shade first. Hot grain straight from the sun gives a wrong answer.
- Bluetooth works in Chrome on Android and on a laptop. On an iPhone you type the numbers.
- The page is in English only so far.
- Nobody has compared it with a real moisture meter yet.

## Safety

- Mouldy grain can hold poisons that cooking does not remove. If grain already smells musty or shows mould, a good reading does not make it safe.
- "Dry enough" is for storing in something airtight. Dry grain in an open sack takes up water again in the rainy season.
- Keep the thermometer's coin cell away from small children. A swallowed cell is an emergency.

## Parts

### To buy

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| Xiaomi thermometer with humidity, model LYWSD03MMC | 1 | $6.50 to $8 | Small, square and white, with a screen. Sold as "Mi Temperature and Humidity Monitor 2". The model number is on the back. | Any thermometer that shows humidity and fits in the jar. You then type the numbers. |

### From the kitchen

You have these already.

| Part | Qty | Estimate | What to look for | Use instead |
| --- | --- | --- | --- | --- |
| Glass jar with a lid that closes tight | 1 | $0 to $1 | About half a litre. It has to be dry inside. Glass is best: you can read the screen through it. | A clear plastic bottle with a wide mouth.<br>A thick zip bag. |
| Table salt and a bottle cap | 2 spoons | $0 to $0.20 | For the one-time check of the thermometer. |  |

Tools: A phone or a laptop with a browser.

## Build

### 1. Open the page

About 2 minutes.

1. On the phone, press "Open Dry Jar" at the top of this page.
2. Add the page to the home screen, so you find it again in the field. After the first visit it works with no internet.
3. Pull the plastic strip out of the thermometer's battery cover. Its screen comes on.

**Check:** The page says "No reading yet". The thermometer shows a temperature and a humidity.

The screen stays empty: open the back with a coin and check the coin cell (CR2032), plus side up.

### 2. Check the thermometer with salt, once

About 5 minutes.

1. Put two spoons of table salt in a bottle cap. Add drops of water until it is wet like slush. It must not become a liquid.
2. Put the cap and the thermometer in the jar. They must not touch. Close the lid and leave the jar in the shade for 8 hours.
3. Wet salt holds the air in a closed jar at 75 %. Read the thermometer through the glass.
4. On the page, open "Check the thermometer with salt", type what it shows and press Save.

![The things you need, side by side: a jar, its lid, a small white thermometer, a heap of paddy and a bottle cap filled with wet salt.](images/exploded.webp)

**Check:** The page says how much the thermometer reads too low or too high. From now on it corrects for that.

More than 10 away from 75: wait longer and check that the lid is tight. If it stays that far off, do not trust this thermometer.

### 3. Fill the jar

About 3 minutes.

1. Take grain from the middle of the heap, not from the top. Let it cool in the shade for half an hour.
2. Dry the jar well. Fill it at least half with grain.
3. Lay the thermometer on the grain, screen up, and close the lid tight. Keep the jar in the shade.

![A glass jar half full of paddy with its lid on. A small white thermometer with a screen lies on top of the grain. A phone next to the jar shows the words: Dry enough to store.](images/hero.webp)

**Check:** After a few minutes the humidity on the screen starts to move.

It does not move at all: the lid leaks, or the jar is nearly empty. Use more grain.

### 4. Read it until it settles

About 5 minutes.

1. After 30 minutes add the first reading: type the two numbers, or press "Read it from the thermometer".
2. Add a reading every 10 minutes. With Bluetooth the page does this by itself while it stays open.
3. Stop when the page no longer says "Not final yet". That is three readings in a row within 1 %. For seed you want to keep, wait two hours.

**Check:** The page shows a final answer in a coloured box.

The number keeps climbing after two hours: the grain was still warm, or the lid leaks.

### 5. Decide

About 1 minutes.

1. "Dry enough to store": the air in the jar is at 65 % or less. Put the grain in something airtight the same day.
2. "Not yet": dry it for one more day and test again.
3. "Too wet": it will go mouldy in storage. Dry it more, or mill and eat it soon.
4. Press "Start a new jar" before the next test.

**Check:** You tested two different batches and the wetter one gave the higher number.

Both give the same number: you did not wait long enough, or the jar was still damp inside.

## How the answer is worked out

The page first adds the salt correction to the humidity. 65 % or less is dry enough, up to 75 % is not yet, above that is too wet.

For paddy it then uses the curve water = A x (h / (1 - h)) ^ B, where h is the humidity as a fraction. A and B were measured at four temperatures; the page takes the values between them for your temperature.

At 30 °C this gives about 11.5 % water at 65 % humidity, and about 14 % at 80 %.

Prices were read on 23 December 2026, at Tk 124.70 for one US dollar.

## Problems

| What you see | What to do |
| --- | --- |
| The page cannot find the thermometer | Bluetooth and Location have to be on in the phone. Use Chrome. Hold the thermometer close. If it is paired with the Xiaomi app, close that app first. |
| The button for Bluetooth is grey | This browser cannot use Bluetooth. That is so on every iPhone. Type the two numbers from the screen. |
| The answer changes from "Not yet" to "Dry enough" and back | The grain is right at the limit. Treat it as not yet, and dry it for another half day. |
| Every batch reads above 80 % | The jar was wet inside, or it is the salt jar. Wash and dry it well and start again. |
| The percentage does not match the buyer's meter | It can be 1 or 2 points off. Please tell us both numbers and the variety: that is how the formula gets better. |
| The readings are gone | They are kept in this browser on this phone only. Clearing the browser's data removes them. |

## Tests

| Test | Result | How |
| --- | --- | --- |
| The sums | Passed | 112 checks: the curve gives back the paper's own numbers, wetter air always means wetter grain, the three answers, the salt correction, and the bytes the thermometer sends |
| The page, with typed readings | Passed | In Chrome at phone width: 63 % gave dry enough, 70 % not yet, 80 % too wet. It refused a humidity of 150, the salt check corrected by 2.3, readings stayed after a reload, and three matching readings over 30 minutes made the answer final |
| With a real thermometer over Bluetooth | Open | Not done yet |
| Against a grain moisture meter | Open | Not done yet |
| The salt check on a real thermometer | Open | Not done yet |

## Files

| File | What it is |
| --- | --- |
| [app/index.html](app/index.html) | The page |
| [app/dryjar.js](app/dryjar.js) | The sums: curve, answers, salt check, Bluetooth bytes |
| [test/test_dryjar.mjs](test/test_dryjar.mjs) | 112 checks of the sums |

## Prices we saw, December 2026

| Part | Price | Shop |
| --- | --- | --- |
| [Xiaomi Temperature and Humidity Monitor 2](https://othoba.com/xiaomi-temperature-humidity-monitor-2-with-bluetooth-advanced-technology-bangladesh-1052424) | Tk 815 to 950 | Othoba, Bangladesh |
| [Grain moisture meter, cheapest kind](https://www.bdstall.com/details/md7822-digital-grain-moisture-meter-92310/) | Tk 2,400 to 4,500 | BDStall, Bangladesh |

## Sources

- [UC Davis Horticulture Innovation Lab, DryCard](https://blog.horticulture.ucdavis.edu/drycard): Dried food in a closed container does not go mouldy below 65 % humidity. Wait up to two hours for a good reading
- [Mousa and others, Sorption isotherms of Malaysian paddy (2012)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4190263): The curve from humidity to water in paddy, at 20, 30, 40 and 50 °C (table 3, drying)
- [Greenspan, Humidity fixed points of saturated salt solutions (1977)](https://nvlpubs.nist.gov/nistpubs/jres/81A/jresv81An1p89_A1b.pdf): Wet table salt holds a closed jar at 75.3 % at 25 °C
- [IRRI Rice Today, moisture and safe storage](https://ricetoday.irri.org/?p=7052): Paddy at 12 to 14 % water is dry enough to store and mill
- [keks51/lywsd03mmc-client](https://github.com/keks51/lywsd03mmc-client): Which Bluetooth value holds temperature, humidity and battery, with a sample. No code was copied
- [BDStall, grain moisture meters](https://www.bdstall.com/details/smart-sensor-ar991-digital-display-grain-moisture-meter-29821): What a moisture meter costs in Bangladesh

<!-- Made from project.json by site/build.mjs. Change project.json, not this file. -->
