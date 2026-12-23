# Contributing

## Tell us about a build

This helps most. Open a [build report](https://github.com/tanzir71/second-build/issues/new?template=build-report.yml) when you have built something, or tried. Say what you used instead of the listed parts, what they cost where you live, and where the guide let you down. A build that failed is as useful as one that works.

A project moves to "Built once" when a report shows it working on real hardware, and to "Built again by someone else" when a second person did it from the guide alone. Add the links of the reports to `reports` in `project.json`. The site counts them.

## Improve a guide

Edit `projects/<name>/project.json`, not the README next to it. The README and the pages are made from it. Good changes: a part that people can find in your country, a price with a link and a shop, a step that was not clear, a problem and its fix.

## Add a project

1. Copy the folder of the project that is closest to yours and change its name. Use small letters and dashes.
2. Fill in `project.json`. The fields are explained below.
3. Put a `hero` and an `exploded` picture in `images/`, both 1200 x 900 as `.webp`, and a 640 x 480 version of each that ends in `-small`. Photos of a real build are best. If you draw them, say so. `tools/render/draw.py` shows how the newer ones were drawn, with no 3D program.
4. If your board serves a web page, keep it as `page/index.html`. `node tools/embed.mjs` finds it and packs it into the firmware, so there is one source. Add `test/state.json` with a made-up answer for `api/state`, and `node tools/mock.mjs` shows the page with no board.
5. Run `node site/build.mjs` and `node tools/check.mjs`. Commit `docs/` too.

What we ask of a project:

- It needs no soldering. Wires go under screws, into levers or onto pins. The check refuses a project without `"noSolder": true`.
- It is useful to someone with little money, and the parts can be bought or salvaged in more than one country.
- Every step ends with a check that the builder can do without extra equipment, and says what to do if it fails.
- It says what it cannot do, and what can hurt someone.
- It works without an account and without internet, or says plainly where it needs them.
- Claims have a source. Tests say what they tested. Nothing is called tested that was not.

### `project.json`

| Field | What goes in |
| --- | --- |
| `slug`, `order`, `name`, `line`, `version` | Folder name, place on the home page, name, one sentence, version |
| `facts` | `time`, `skill`, `power`, `internet` |
| `costNote`, `alt` | What the cost covers. Descriptions of the two pictures for people who cannot see them |
| `why`, `does`, `limits`, `safety` | Lists of short paragraphs |
| `partGroups` | Groups of parts. `counts: true` puts a group into the total |
| `parts` | `id`, `group`, `name`, `qty`, `usd` (low and high for the whole line), `find` (what to look for), `instead` (list) |
| `tools` | List |
| `wiring` | One block for each board: `modules` with `pins`, each `[from, to, colour, note]`. The drawing is made from this |
| `steps` | `title`, `minutes`, `do` (list), `check`, `wrong`. Optional: `wiring` (numbers of the blocks to show, from 0) and `image` |
| `problems` | `see` and `fix` |
| `tests` | `what`, `how`, `state`: `pass` or `open` |
| `prices`, `sources`, `code`, `log` | Real prices with links, sources and what you used from them, files with a description, versions |
| `notes`, `reports` | Optional. Extra sections with `title` and `text`. Links to build reports |
| `topics`, `caption` | Optional. A few words shown on the picture, and the line under it. Say there if the picture is drawn |
| `noSolder` | Has to be `true`: nothing is soldered |
| `offline` | Optional. `true` when it works with no internet. It becomes a filter on the home page |
| `featured` | Optional. The top of the home page shows six projects, picked by chance from all of them on every visit. `true` puts the project among the six that a browser with scripts turned off shows |
| `app` | Optional, for a project that is a web page itself: `{ "path": "app", "label": "Open the page" }`. The folder is copied to the site and gets a button |

## Point to a project by someone else

The home page has a list of good projects that are not ours. To add one, add an entry to `site/elsewhere.json`: its name, who made it, one line on what it does, what to buy, and the address of its own page. Under each tile the site shows our own version of the idea, so also give either `ours` (the folder name of our project) with `oursNote` (one line on how ours differs), or `gap` (one sentence on why we have none). Only projects that run on a ready-made board, and none whose main use is to attack other people's devices or networks.

## Writing

Short sentences and common words. Many readers use English as a second or third language. Say what to do, then how to see that it worked. Leave out jokes and slang.

## Secrets

No passwords, Wi-Fi names, keys or tokens in the code, the pictures or the issues. The firmware asks for them on first start and keeps them on the board.
