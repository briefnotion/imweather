# imweather

An overhead map of where you are, zoomable, with the real-time rain on it, drawn with [Dear ImGui](https://github.com/ocornut/imgui).
It is the pictures-and-buttons sibling of [vtweather](https://github.com/briefnotion/vtweather) (which draws in a terminal with letters and
thin lines): the same map data, radar, rain contours, saved places, GPS "driving" card and keys, with real lines, a real picture of the
rain, and buttons you can touch.

It runs two ways, from the same program:

- **Inside an [imterm](https://github.com/briefnotion/imterm) console.** The program runs wherever you start it (also over `ssh`, on another
  machine), and only what Dear ImGui drew is sent to the console and painted there. Nothing to install on the machine you sit at but imterm.
- **In a window of its own** (GLFW and OpenGL), anywhere else, or with `--window`.

**Status:** first form, beta. The whole of vtweather is here (the map, the live NOAA rain radar as a picture and as contour lines, zoom and pan,
go to a place, saved places, grid, city names, scale bar, the key to the rain, the GPS driving card, following the car, heading up, settings).
Not yet: the animated loop of the last hour or two, alerts.

## Quick start (Debian, Ubuntu, Raspberry Pi OS)

1. The tools it needs (once):

        sudo apt install -y git g++ cmake libcurl4-openssl-dev libglfw3-dev libgl-dev

2. Get the code (the libraries are submodules):

        git clone --recursive --shallow-submodules --depth 1 https://github.com/briefnotion/imweather.git

3. Install it (builds it first; a few minutes on a Raspberry Pi) and run it:

        cd imweather/build && ./install && imweather

   `./install` puts the program in `~/.local/bin` (`./install --system` for everyone, `./install DIR` for another place, `./install --remove`
   to take it away), its map and icons in `~/.local/share`, and a menu entry. `./m` only builds (`./m test` builds the tests and runs them);
   then `./imweather` runs it from the build folder. Or by hand: `cmake -B build && cmake --build build -j4 && ./build/imweather`
   (`-DIMWEATHER_TESTS=OFF` skips the test programs).

   Run in an imterm console it draws there; anywhere else it opens a window.

It needs an internet connection for the radar; without one it draws the map (and the last pictures it kept: see "Where things are kept").

**First run:** press `/` and type the name of your city (or a latitude and longitude), then Enter. The *Save place* button (or `m`) keeps where
you are looking as a place of your own. Where you leave the map is remembered for next time.

### From a Windows machine, over ssh

With imterm on the Windows machine, a desktop icon that runs imweather on a Linux machine:

    imterm.exe --hold --title imweather ssh -t user@host imweather

(imterm's `tools/make_shortcut.ps1` makes the shortcut.) The map is drawn by the program on the Linux machine and sent as ImGui's drawing, so a
frame is about 100-200 KB when something changes and nothing at all when nothing does; a LAN is plenty, a slow link will feel it (try `--no-aa`).

### A package

`packaging/make_deb.sh 0.1.0-beta` makes `build/imweather_0.1.0~beta_<arch>.deb` from a built tree; install it with `sudo apt install ./imweather_*.deb`.

## Using it

The buttons are on the left; `Menu` folds the list away. The mouse wheel zooms (about the pointer), a drag moves the map. A touch screen that
arrives as plain mouse clicks works: the buttons are big, and `+` and `-` are on top.

| key | button | does |
|---|---|---|
| `+` `=` / `-` `_` | **+** / **-** | zoom in / out (each press shows 80 % of the distance) |
| `w` `a` `s` `d` or the arrows | | move up (north), left, down, right, a tenth of the screen |
| `/` or `l` | Go to | type part of a city's or a saved place's name, or a latitude and longitude; Up and Down choose, Enter goes, Escape closes |
| `m` | Save place | save the middle of the map under a name (the zoom is kept with it) |
| | Places | list your saved places: go to, change, delete |
| `g` | Grid | lines of latitude and longitude, with their numbers |
| `n` | Names | city names (the bigger ones when zoomed out), and your own places |
| `k` | Rain key | the key to the rain colours and the four bands (light, moderate, heavy, severe) |
| `f` | Follow car | the map stays centred on the car (needs the GPS); any move of your own lets go |
| `h` | Heading up | turn the map so the way the car goes is up, while following and moving; north up when slow |
| | Keys | keep the card of keys on screen (it shows at the start and for 5 seconds after any key) |
| | Settings | where the map starts, refresh, contact, GPS file (see below) |
| `q` | Quit | quit |

The windows: the radar's own words (scan time, how old, why an update failed) and the key to the rain are bottom right; where the map is
centred, how wide it is and which way is up are bottom left; the scale bar is between them; the GPS card is top right.

Command line:

    imweather [--settings FILE] [--basemap FILE] [--offline] [--no-cache] [--stats] [--no-aa]
              [--window] [--width N] [--height N] [--scale X] [--snapshot FILE [--frames N] [--keys TEXT]]

`--window` opens a window even inside imterm; `--scale X` makes letters and buttons bigger (or smaller); `--offline` asks the radar service for
nothing; `--no-cache` reads and writes nothing between runs; `--no-aa` draws lines without antialiasing (half the points to send);
`--stats` shows the size of the drawing and how long it took. `--snapshot FILE` draws the frames in memory (no window, no console), with
`--keys` typed first, and writes the last as a PNG: it is how the program is looked at with no screen, and how the tests work.

## Settings

`settings.sample.json` shows them. The Settings button edits and saves them (to `~/.config/imweather/settings.json`; a file named with
`--settings`, or `settings.json` in the folder you run from, is written back where it is). The program reads, in this order:
`--settings FILE`, `./settings.json`, `~/.config/imweather/settings.json`, vtweather's `~/.config/vtweather/settings.json` (read, never written),
`./settings.sample.json`, the built-in defaults. A missing or damaged file never stops it: the notes card says what was wrong.

| setting | meaning |
|---|---|
| `location` | `lat`, `lon`: where the map starts when there is no remembered view (the latitude is limited to 80 either way); `name` is not shown |
| `zoom_km` | the ground distance across the window at that first start, 2 to 6000 (the files keep kilometres; the screen shows miles too) |
| `refresh_minutes` | how often to ask for new radar, never less than 5 |
| `user_agent_contact` | optional, how a data service can reach you; sent in the User-Agent |
| `remember_view` | `true` (default): start where you were looking last time |
| `cache_dir` | where pictures and the last view are kept; empty means the usual place |
| `gps_file` | the file the GPS position is read from; `/dev/shm/exchange/gps.json` by default, empty means no GPS |
| `moving_mph` | the speed at and above which the car counts as moving, 1 to 30 (5 by default) |

### Where things are kept

- `~/.config/imweather/` (or `$XDG_CONFIG_HOME/imweather`): `settings.json`, `places.json`. With none of its own, imweather reads vtweather's
  `~/.config/vtweather/` files and never changes them: the first save writes imweather's.
- `~/.cache/imweather/` (or `$XDG_CACHE_HOME/imweather`): the last radar pictures (so a restart shows rain at once, and with no network the last
  picture is there, marked with its age) and where you were looking. Nothing leaves your machine but the radar requests below.

## The GPS

On the Raspberry Pi in the car the position comes from rasfled2, which writes it about once a second to `/dev/shm/exchange/gps.json` (a folder in
RAM). imweather only reads that file and knows nothing else of rasfled2: if it is not running there is simply no GPS. See `src/gps_feed.h` for the
file's layout. An arrow shows the car's direction of travel while it moves; below `moving_mph` the marker is a ring, and the position is held
(a GPS wanders when standing still, and a map that follows it must not crawl). `tools/gps_sim.cpp` writes a made-up drive to a file, to try it
with no car: `./build/gps_sim --help`.

## Being kind to the data services

The radar comes from free services that owe us nothing. All web access goes through one place (`Fetcher::get()` in `src/fetch.cpp`), and its rules
are in `src/request_policy.cpp`: every request says who is asking (`imweather/0.1 (+https://github.com/briefnotion/imweather; your contact)`);
at least 2 seconds between requests, one at a time; after a failure it backs off (30 s, then 1, 2, 4 minutes ... up to 30, longer if the server
says `Retry-After`); never more than 120 requests an hour; a picture only at start, when the one in use is older than `refresh_minutes`, and when
the view has moved off every picture held; the last 8 pictures are kept in memory; https only, with time and size limits.

## How it is built

- Everything that is not drawing is copied from vtweather and has no ImGui in it (`src/*.cpp`, library `imweather_core`): the view (Mercator,
  with the heading turn built in; its unit here is the pixel), the base map (`data/basemap.bin`, made from Natural Earth by `tools/make_basemap`),
  the radar (a PNG reader of its own, the NOAA WMS source, a worker thread, a cache, a store), the rain contours, saved places, the GPS and the car.
  Nothing on the drawing thread waits for the network or for decoding.
- The map is drawn as geometry: rings simplified, cut to the window and triangulated (`geometry.cpp`, `map_geometry.cpp`), so a view holds about the
  same few thousand points at every zoom, which also keeps the frames small for imterm. The rain is a texture (the radar picture, laid on in strips
  because it is linear in latitude and the map is Mercator) with the contour lines over it.
- `src/app/` is the drawing: `app.cpp` (one frame), `panels.cpp` (the windows), `overlay_draw.cpp`, `radar_draw.cpp`, `map_draw.cpp`, and `main.cpp`
  (imterm, or GLFW and OpenGL, and the textures for each). `imterm_remote/` is the part of imterm that goes into an ImGui program (MIT, copied from
  [imterm](https://github.com/briefnotion/imterm)); `third_party/imgui` is the Dear ImGui the program is built with (a submodule at the commit imterm
  uses). It also builds with Dear ImGui 1.91.9 and newer: `-DIMWEATHER_IMGUI_DIR=/path/to/imgui`.
- **Its look comes from where it runs.** In an imterm console (rasfled's, in a car, or imterm on a desk) the console hands down its colours and style
  (imterm's *theme*): the buttons, panels and text have the host's look, and everything follows it as it fades or goes into corpo mode. The map's
  own colours (land, water, roads, grid, names) go through `ink()` in `src/app/theme.h`, so they follow corpo mode too; the rain's colours (a scale
  that means something) do not. Run in a window of its own it uses its own dark style, and `ink()` gives each colour back as it is. The
  antialiasing option (`--no-aa`) is kept through the theme by a style hook in `main.cpp`. The text takes the console's text size too (the
  font is 16 pixels in a window of its own, 18 in imterm), and `--scale` multiplies that. (With Dear ImGui before 1.92 the font is made once, so it
  keeps its own size.)
- The font is Roboto Medium, kept in `src/app/ui_font.cpp` as Dear ImGui keeps fonts (Apache License 2.0).
- Not supported across imterm: `ImDrawList::AddCallback` and viewports; nothing here uses them.

Strict build: `-Wall -Wextra -Werror`, C++17, g++ 12 and newer. `-DIMWEATHER_STRICT=OFF` lets a newer compiler's new warnings through.

## Tests

    cmake -B build && cmake --build build -j4 && ctest --test-dir build --output-on-failure

None needs a window, a screen or a network (a small web server of their own stands in for the radar service). The program's own tests
(`tests/app_tests.cpp`) run whole frames through a software renderer (`src/app/soft_render.cpp`) and read the pixels: land and water, the rain, the
windows being typed into and clicked, the GPS and the car. `IMW_DUMP_DIR=/some/folder build/imweather_app_tests` also writes the pictures as PNGs.

## License

GPL-3.0 (see LICENSE). Dear ImGui, `imterm_remote` and nlohmann/json are MIT; the font is Apache-2.0; Natural Earth data is public domain;
NOAA's radar is a public service of the US government.
