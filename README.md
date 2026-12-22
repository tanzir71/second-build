# Second Build

Hardware projects you can build yourself, with everything needed to do it: parts and what to use instead, wiring, code, files to print, and a guide that shows how to check every step.

The guides are written for places where parts are hard to get, money is short and the internet is not always there. A project counts as finished when a **second** person has built it from the guide alone.

**The site: [tanzir71.github.io/second-build](https://tanzir71.github.io/second-build/)**

| Project | What it does | Parts, estimate | Build status |
| --- | --- | --- | --- |
| [Pond Watch](projects/pond-watch) | Runs a fish pond's air pump through the night, and warns about hot water, low water and a low battery | $19 to $41, pump and battery extra | Tested on a computer |
| [Door Hand](projects/door-hand) | Slides the bolt you already have on the inside of your door, from a button or your phone. Your hand still works it | $31 to $67 | Tested on a computer |
| [Ask Box](projects/ask-box) | A child holds a button and asks. A program on a computer at home answers, and nothing leaves the house | $17 to $46, computer extra | Tested on a computer |
| [Dry Jar](projects/dry-jar) | Tells you if paddy or seed is dry enough to store. One small thermometer, a jar and a web page. No soldering | $7 to $8 | Tested on a computer |
| [Power Log](projects/power-log) | Writes down every power cut: when the power went and for how long. One board on a phone charger. No soldering | $4 to $7 | Tested on a computer |
| [Call Bell](projects/call-bell) | Press a button at the gate or by a bed, and a bell rings in another room. Two boards that talk by radio. No soldering | $9 to $18, chargers extra | Tested on a computer |

## Read this first

**Nobody has built any of these on real hardware yet.** They are concepts, worked out as far as a computer allows. The firmware compiles, the logic has tests, and the moving parts of the bolt drive were checked on a computer for 15 sizes of bolt. That does not show that they work on your table. The pictures are drawn by a program. They are not photos.

Each project lists what was tested and what is still open. Read its safety part before you start, above all for the lock and for anything near water.

Built one? [Tell us what happened](https://github.com/tanzir71/second-build/issues/new?template=build-report.yml), also when it did not work.

## The website

The site in `docs/` is plain HTML, CSS and one small script. It works from any folder on any web host, without a database or a server program.

- **Any web host:** copy the contents of `docs/` to the server.
- **GitHub Pages:** Settings, Pages, "Deploy from a branch", branch `main`, folder `/docs`. If Pages serves the root of the repository instead, the `index.html` there sends visitors on to `docs/`.
- **On your computer:** `python3 -m http.server -d docs`, then open `http://localhost:8000`.

A project page is about 90 to 170 KB with pictures and fonts. Pages that were opened once also open without internet, if the site is served over https.

To change something, edit `projects/*/project.json` or `site/`, then:

```sh
node site/build.mjs      # writes docs/ and the README of each project. Needs Node 18, no packages
node tools/check.mjs     # finds missing files, wrong pins and dead links
node tools/embed.mjs     # after a change to a page that a board serves: packs it into the firmware
```

The design was made in Figma first. `design/` holds the first version of the pages as pictures, and its colours, spaces and type in `tokens.json`. The site has since been redesigned in the same Figma file.

## Run the tests

```sh
cd projects/pond-watch/test && g++ -std=c++17 test_aerator.cpp -o /tmp/t && /tmp/t
cd projects/door-hand/test  && g++ -std=c++17 test_bolt.cpp -o /tmp/t && /tmp/t && python3 check_linkage.py
cd projects/door-hand/test  && g++ -std=c++17 test_protocol.cpp -lcrypto -o /tmp/tp && /tmp/tp && node test_remote.mjs /tmp/tp
cd projects/ask-box/test    && g++ -std=c++17 test_wav.cpp -o /tmp/t && /tmp/t && python3 test_helper.py
cd projects/dry-jar/test    && node test_dryjar.mjs
cd projects/power-log/test  && g++ -std=c++17 test_cuts.cpp -o /tmp/t && /tmp/t
cd projects/call-bell/test  && g++ -std=c++17 test_bell.cpp -o /tmp/t && /tmp/t
```

`test_protocol.cpp` needs the OpenSSL headers. The part of `test_remote.mjs` that talks to a real server runs only when Mosquitto is installed. `check_linkage.py` says at its top which packages it needs. `node projects/power-log/test/mock_board.mjs` starts a pretend Power Log board, to try its page in a browser.

## Folders

```
projects/<name>/project.json   everything the pages say: parts, wires, steps, problems, sources
projects/<name>/firmware       program for the board
projects/<name>/cad            sources, and files to print or cut
projects/<name>/test           tests that run on a computer
design/                        the pages as designed, and the design values
site/                          turns the project files into docs/
tools/                         checks, and the scripts that draw the pictures
```

## Add a project

One folder with one `project.json`. The pages come from it, so there is nothing to design. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

MIT, for the code, the 3D files, the guides and the pictures. The fonts in `site/fonts` are Atkinson Hyperlegible Next and Mono, under the SIL Open Font License. The Arduino core and the libraries that the firmware uses are not part of this repository and keep their own licences.
