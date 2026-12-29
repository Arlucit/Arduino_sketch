[Italiano](README.md) · **English** · [简体中文](README.zh-CN.md)

# Tetris Weather Clock

Tetris-block clock for **ESP32 WROOM** and a **64×32 HUB75** panel, with animated weather.

**[➡ Install page](https://bancolab70.github.io/ESP32_sketch/tetris-weather-clock/web/)** — from Chrome or Edge on a computer, with the ESP32 connected over USB.

- **Big time**: digits 28 pixels tall and 12 wide, thick-stroked (3×7 grid of 4 px blocks), made of real tetrominoes, each in a different vivid color (red, orange, yellow, green, cyan, blue, purple) with strong relief. Pieces fall one at a time, rotate and slide sideways while falling, and stack into the digit. When a digit changes, the old pieces fall off the panel.
- **Scrolling**: the change between pages scrolls from right to left; the speed is adjustable from the web page (about 1.6 s to 0.2 s).
- **Small weather**: city and country name at the top (it scrolls if long), animated icon (rotating sun, moon and stars, clouds, rain, snow, thunderstorm, fog), colored thermometer and drop with temperature and humidity in small type.
- **3-day forecast**: for each city you choose (the "3 days: yes/no" switch in the web page) a screen with today, tomorrow and the day after: day abbreviation, icon, humidity with %, high/low temperature, city name and the city's **local time**. It does not replace today's weather, which always stays.
- **Adjustable speed** from the web page (1–10), with the "Save and replay the animation" button to see the effect right away.
- **Several cities**: the first shows big time + weather; from the second on, each city has a single screen with weather and local time (max 6; add/remove/make main from the web).
- **Scrolling messages**: text pages (color, small/large size), max 6, managed from the web.
- Speeds adjustable from the web: falling blocks, scrolling between pages, messages.
- Web configuration page: cities, messages, °C/°F, 12/24 hours, brightness (also automatic with the LDR and with a timed night window), screen durations.
- Wi-Fi configurable from the phone (captive portal), no password in the code.
- **Change the Wi-Fi network from the web page**: "Scan networks", pick the network (or enter a hidden one), password, "Connect". If the new network does not answer within 15 seconds the display goes back to the previous one.
- Time via NTP; time zone and daylight saving follow the chosen city.
- **5 languages** (italiano, English, español, français, Deutsch): chosen from the menu in the Wi-Fi portal at first start and changeable at any time from the web page. The web page texts, the weather conditions and the city names (they arrive in the chosen language) change.
- **Restart from the web page** (without losing the Wi-Fi) and an **emergency hotspot** `TetrisClock` (password `tetrisclock`, address `192.168.4.1`) that can be turned on from the page; it switches on by itself if the home Wi-Fi is missing for more than a minute.
- Compressed web page and multi-connection HTTP server for quick answers; at the top it shows the response time and the free memory.
- **8 more clock styles** (besides Tetris, which stays style 0): big digits, seven-segment, with seconds, analog, minimal, small analog, full screen and **Tetris weather** (see below). Chosen from the web page with thumbnails and a live simulation, with 4 fonts and custom colors.
- **Tetris weather (style 8)**: color time, **city name** at the top (it scrolls if long), current icon and temperature, **a new block falls every second** on a stack that fills and empties by itself, and three columns with **today, tomorrow and the day after** (day name in the chosen language, icon and temperature). Chosen from the web page with an animated preview.

  ![Tetris weather](docs/pannello-tetris-meteo.gif)
- **Emoji and images** in messages, also animated GIFs (frame time, scroll or fixed), with an animated preview in the web page; messages can be edited.
- Color **background** with independent brightness.
- **Live view** `http://tetrisclock.local/live`: the animated panel on a monitor or phone (full screen with a tap; it uses some memory while open).
- **Browser update (OTA)**: the web page checks GitHub by itself for a new version and installs it with one click; you can also upload a `.bin` by hand.
- **More stable Wi-Fi**: it connects to the access point with the best signal.
- One-click browser installation (ESP Web Tools).

## What it looks like

![Panel demo](docs/demo-pannello.gif)

**[▶ Full demo video (panel + web interface)](docs/demo.mp4)** — a faithful simulation of the firmware drawing, not a recording of the real panel.

The images are faithful reconstructions of the firmware drawing (same font, positions and colors); on the real panel the colors depend on the model. In the web page the data are examples. The web interface screenshots are in Italian.

| Time | Weather (main city) |
|---|---|
| ![Time](docs/pannello-time.png) | ![Weather](docs/pannello-weather.png) |

| Rain | Other cities: weather and time together |
|---|---|
| ![Rain](docs/pannello-rain.png) | ![Cities](docs/pannello-city.png) |

| Scrolling message (large) |
|---|
| ![Message](docs/pannello-msg.png) |

### Pages and rotation order

1. Big **time** (falling blocks)
2. **Weather** of the first city
3. **3-day forecast** of the first city (if on)
4. **Other cities**, one page each with weather and local time, followed by their forecast (if on)
5. Scrolling **messages**, one per page

![3-day forecast](docs/pannello-previsioni.png)

### Web interface (`http://tetrisclock.local`, or `http://192.168.4.1` from the hotspot)

![Web interface](docs/interfaccia-web.png)

From the page you manage: cities (add, remove, make main, 3-day forecast yes/no for each), messages (text, color, size), units and time format, day and night brightness with times, falling speed, scrolling speed between pages and messages, page durations, Wi-Fi network, emergency hotspot (on/off) and board restart.

## Power use, Home Assistant and Alexa (since 1.5.0)

- **Live power use**: a page in the rotation shows the kW in big digits, a segmented bar (green, amber, red) and today's kWh. It only appears while Home Assistant keeps sending data (valid for 90 seconds); if the power goes above 85% of the limit, the page jumps ahead of the others.
- **Meter limits**: 3.3 kW by day, 6 kW from 23:30 to 07:00, on Sundays and on Italian public holidays (Easter Monday included). Change them from `http://tetrisclock.local/ha`.
- **Over-limit alarm** (since 1.5.3): when power goes above the limit in force, the power page stays fixed for 1 minute, on a black background with a red frame and digits flashing between white and color; then the panel goes back to the other pages and, if power is still over the limit, the alarm returns after another minute.
- **Adjustable times and wave** (since 1.5.4): on the `/ha` page you set the seconds of the power page (3-120) and those used above 85% of the limit; at the bottom left a sine wave scrolls and grows with the power use.
- **Network check** (since 1.5.3): the board checks by itself that Wi-Fi works and, if the network locks up, re-associates with the router (and as a last resort restarts), so power use resumes without intervention.
- **Home Assistant**: the `/ha` page generates the YAML package to copy into `/config/packages/tetrisclock.yaml` (light with brightness, clock style, scrolling yellow message, reboot, power feed). API: `/api/ha/power` (POST `w`, `kwh`), `/api/ha/cmd` (POST `on`, `br`, `style`, `msg`), `/api/ha/state`, `/api/ha/limits`.
- **Alexa**: the board shows up as two Philips Hue lamps ("Orologio Tetris" for on/off and brightness, "Stile Tetris" where the brightness picks the style). No subscription needed: "Alexa, discover devices". The names can be changed from `/ha`.
- OTA updates keep working (the version check was verified with Alexa enabled).

## Pinout (ESP32-Trinity)

![ESP32 WROOM → HUB75 wiring diagram](docs/schema-collegamento.png)

| Signal | GPIO | Signal | GPIO |
|---|---|---|---|
| R1 | 25 | A | 23 |
| G1 | 26 | B | 19 |
| B1 | 27 | C | 5 |
| R2 | 14 | D | 17 |
| G2 | 12 | E | 18 |
| B2 | 13 | LAT | 4 |
| CLK | 16 | OE | 15 |

Optional LDR on GPIO 35. The signals go to the panel's **HUB75** connector (16-pin IDC); GPIO 35 is input only and needs a voltage divider with one resistor. Power the panel from **5 V** separately (at least 2–4 A at high brightness) with the ground shared with the ESP32. With the ESP32-Trinity board the wiring is already done. To change the pins edit the `#define PIN_*` at the top of `src/main.cpp`.

## Automatic installation from the browser

The `web/index.html` page installs the firmware with one click over USB (ESP Web Tools). **It does not work if you open it by double-clicking**: the browser blocks it because it does not come from `https://` or `http://localhost`. There are two ways to open it correctly:

**A. On your computer (Python 3 required)**
1. Open the `web` folder.
2. Windows: double-click `avvia-installer.bat`. Mac/Linux: double-click `avvia-installer.command` (or `./avvia-installer.command` from a terminal).
3. `http://localhost:8000` opens: connect the ESP32 with a USB **data** cable and press the button.

**B. Online with GitHub Pages**
1. In the repository: *Settings → Pages → Build and deployment → Deploy from a branch*, branch `master`, folder `/ (root)`.
2. After a minute the page is at `https://USER.github.io/REPO/tetris-weather-clock/web/` (for this repository: https://bancolab70.github.io/ESP32_sketch/tetris-weather-clock/web/).

Requirements: **Chrome or Edge on a computer** (Firefox, Safari and phones do not support the browser serial port) and an internet connection (the library is downloaded from `unpkg.com`). If the port does not appear, install the CP210x or CH340 driver and try another cable; if it stays on "Connecting", hold `BOOT`. Installation erases the board memory and at first start the Wi-Fi portal appears with the language choice.

## Build with Arduino IDE (recommended)

The `TetrisWeatherClock/` folder is the ready sketch: open the `TetrisWeatherClock.ino` file with **File > Open** (the two `.h` files must stay in the same folder).

1. **ESP32 core**: *Tools > Board > Boards Manager*, install **esp32 by Espressif Systems** (2.0.17 recommended; if you use 3.x and an I2S pin error appears, go back to 2.0.17). If the URL is missing: *File > Preferences > Additional boards manager URLs* `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. **Libraries** (*Tools > Manage Libraries*): `ESP32 HUB75 LED MATRIX PANEL DMA Display` (mrcodetastic, 3.0.x), `Adafruit GFX Library` (accept the dependencies, e.g. BusIO), `WiFiManager` (tzapu, 2.0.17), `ArduinoJson` (7.x).
3. **Board**: *ESP32 Dev Module*. **Partition Scheme**: *Default 4MB with spiffs*. **Upload Speed** 115200 (at 921600 it may give "Unable to verify flash chip connection").
4. Press **Upload**. If it stays on "Connecting...", hold BOOT on the ESP32.
5. For the browser install page: *Sketch > Export compiled binary*; the `build` folder contains bootloader, partitions and app separately (with core 2.0.17 there is no `.merged.bin` file): `web/firmware/tetris-clock.bin` is already the merged image (bootloader 0x1000, partitions 0x8000, app 0x10000) built with esp32 core 2.0.17 and HUB75 3.0.10.

## Manual build (PlatformIO, alternative)

```
pio run -t upload
```

## First start

1. Join the Wi-Fi network `TetrisClock` (the portal opens; otherwise `192.168.4.1`), choose your network and the **language** from the "Lingua / Language" menu.
2. The display scrolls the setup address. Open `http://tetrisclock.local` (or the IP) and set the city.

## If it stays on "NTP Sync"

The board needs internet for the time (NTP) and for the weather. If the Wi-Fi it is connected to has no internet, or blocks DNS, the display stays on "NTP Sync". To see what is happening open the serial monitor at 9600 baud: `[WiFi]` shows IP, router and DNS; `[DNS] ... r=0` means names do not resolve (a network problem, not a board problem). Connect the board to a network with internet ("Reset Wi-Fi" button or hotspot).

## Code structure

- `src/main.cpp`: display, weather, Wi-Fi, web page API
- `src/FastServer.h`: small HTTP server on `esp_http_server` (several connections at once, TCP_NODELAY)
- `src/ui.html`: source of the web page; `src/WebUI.h` is its compressed (gzip) version embedded in the firmware. After every change, regenerate the header (see the Italian README for the one-line command).
- `src/TetrisEngine.h`: the block engine (no dependencies). It splits each digit into pieces, precomputes and checks each piece's path (rotations, moves, fall) and replays it tick by tick
- `src/TextUtil.h`: strips accents from city names (the panel font is ASCII only)
- `tools/engine_test.cpp`: engine test on the computer, without the board: `g++ -std=c++11 -Isrc tools/engine_test.cpp -o /tmp/engine_test && /tmp/engine_test`

## Tuning in the code

- Speed: table of milliseconds per tick in `tickMs()` (`main.cpp`)
- Scroll duration: table in `trMs()` in `main.cpp`; piece colors: `KC` in `main.cpp`
- Digit position: `SLOT_X` in `main.cpp`; digit shape: `FONT` in `TetrisEngine.h`
- `DEFAULT_TZ`: time zone used before the city is known
- Wrong colors or noise on the panel: in `setupDisplay()` try `mxconfig.clkphase = false;` or `mxconfig.driver = HUB75_I2S_CFG::FM6124;`
- Automatic brightness: the LDR reading interval is in `updateBrightness()`

## Notes

- In 12-hour format the time stays in the same positions (when the hour has one digit, the first is left empty) and a small cyan dot at the bottom marks PM.
- Weather comes from [Open-Meteo](https://open-meteo.com/) (no API key): it is the city's data, not a local sensor's.
- HTTPS requests do not verify the certificate (`setInsecure()`): fine for public weather data.

## Versions

Old versions are in [`web/firmware/archivio`](web/firmware/archivio/).

| Version | What's new |
|---|---|
| 1.5.6 | New GitHub address (bancolab70) for updates and an update check with a time limit, so it no longer hangs on "Checking". Install it once over USB if the board has an earlier version |
| 1.5.5 | GitHub version list in the web page: pick and install without downloading files. OTA update from 1.3.0 |
| 1.5.4 | Power-page times adjustable from the web and a moving wave on the power page. OTA update from 1.5.0 |
| 1.5.3 | Over-limit alarm (page fixed for 1 minute, red flashing frame on black) and a network check against Wi-Fi lock-ups. OTA update from 1.5.0 |
| 1.5.0 | Live power use on the panel (kW, segmented bar, kWh), 3.3/6 kW meter limits, `/ha` page with a Home Assistant package (light, style, messages, reboot) and Alexa (two Hue lamps). Updatable over OTA from 1.4.0 |
| 1.4.0 | New clock style 8 "Tetris weather": blocks falling every second, city name, weather and 3-day forecast on the display, with an animated preview in the web page. Updatable over OTA from 1.3.0 |
| 1.3.0 | Emoji, images and animated GIFs in messages, message editing and preview, background color, `/live` view. New partition scheme (1.5 MB app, 896 KB for images) |
| 1.2.0 | 7 clock styles, browser OTA update, Wi-Fi on the best signal. "Minimal SPIFFS" partition scheme (with OTA) |
| 1.1.0 | Earlier version (updatable only over USB) |

## License

Free for noncommercial use ([PolyForm Noncommercial 1.0.0](LICENSE)). To include it in a product you sell, a commercial license is required: **USD 1.00 per product sold**, see [COMMERCIAL.md](COMMERCIAL.md) (contact: bancolab70@gmail.com). Third-party notices: [NOTICE.md](NOTICE.md).

## ☕ Buy me a coffee

If you like the project, you can buy me a coffee with PayPal (postamiaok@gmail.com): [☕ Buy me a coffee](https://www.paypal.com/donate/?business=postamiaok%40gmail.com&no_recurring=0&item_name=Offrimi+un+caff%C3%A8+-+Tetris+Weather+Clock&currency_code=EUR). It is a free, voluntary donation and does not change the license.
