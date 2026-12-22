# Second Build

Hardware projects you can build yourself, with everything needed to do it: parts and what to use instead, wiring, code, files to print, and a guide that shows how to check every step.

The guides are written for places where parts are hard to get, money is short and the internet is not always there. A project counts as finished when a **second** person has built it from the guide alone.

| Project | What it does | Parts, estimate | Build status |
| --- | --- | --- | --- |
| [Pond Watch](projects/pond-watch) | Runs a fish pond's air pump through the night, and warns about hot water, low water and a low battery | $19 to $41, pump and battery extra | Tested on a computer |
| [Door Hand](projects/door-hand) | Turns the inside knob of the lock you already have, from a button or your phone. The key still works | $29 to $68 | Tested on a computer |
| [Ask Box](projects/ask-box) | A child holds a button and asks. A program on a computer at home answers, and nothing leaves the house | $17 to $46, computer extra | Tested on a computer |

## Read this first

**Nobody has built any of these on real hardware yet.** They are concepts, worked out as far as a computer allows. The firmware compiles, the logic has tests, and the printed parts of the lock were checked for collisions. That does not show that they work on your table. The pictures are drawn from the 3D files. They are not photos.

Each project lists what was tested and what is still open. Read its safety part before you start, above all for the lock and for anything near water.

Built one? [Tell us what happened](https://github.com/tanzir71/second-build/issues/new?template=build-report.yml), also when it did not work.

## The website

The site in `docs/` is plain HTML, CSS and one small script. It works from any folder on any web host, without a database or a server program.

- **Any web host:** copy the contents of `docs/` to the server.
- **GitHub Pages:** Settings, Pages, "Deploy from a branch", branch `main`, folder `/docs`.
- **On your computer:** `python3 -m http.server -d docs`, then open `http://localhost:8000`.

A project page is about 50 to 90 KB with pictures and fonts. Pages that were opened once also open without internet, if the site is served over https.

To change something, edit `projects/*/project.json` or `site/`, then:

```sh
node site/build.mjs      # writes docs/ and the README of each project. Needs Node 18, no packages
node tools/check.mjs     # finds missing files, wrong pins and dead links
```

The design was made in Figma first. `design/` holds every page of it as a picture, and the colours, spaces and type in `tokens.json`. The pictures of the projects are simpler drawings there. The site uses the full renders.

## Run the tests

```sh
cd projects/pond-watch/test && g++ -std=c++17 test_aerator.cpp -o /tmp/t && /tmp/t
cd projects/door-hand/test  && g++ -std=c++17 test_turn.cpp -o /tmp/t && /tmp/t
cd projects/door-hand/test  && g++ -std=c++17 test_protocol.cpp -lcrypto -o /tmp/tp && /tmp/tp && node test_remote.mjs /tmp/tp
cd projects/ask-box/test    && g++ -std=c++17 test_wav.cpp -o /tmp/t && /tmp/t && python3 test_helper.py
```

`test_protocol.cpp` needs the OpenSSL headers. The part of `test_remote.mjs` that talks to a real server runs only when Mosquitto is installed. `check_geometry.py` says at its top which packages it needs.

## Folders

```
projects/<name>/project.json   everything the pages say: parts, wires, steps, problems, sources
projects/<name>/firmware       program for the board
projects/<name>/cad            OpenSCAD sources and STL files
projects/<name>/test           tests that run on a computer
design/                        the pages as designed, and the design values
site/                          turns the project files into docs/
tools/                         checks, and the script that draws the pictures
```

## Add a project

One folder with one `project.json`. The pages come from it, so there is nothing to design. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

MIT, for the code, the 3D files, the guides and the pictures. The fonts in `site/fonts` are Atkinson Hyperlegible Next and Mono, under the SIL Open Font License. The Arduino core and the libraries that the firmware uses are not part of this repository and keep their own licences.
