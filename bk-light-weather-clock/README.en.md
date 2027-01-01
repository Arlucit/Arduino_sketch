[Italiano](README.md) · **English** · [简体中文](README.zh-CN.md)

# B.K. Light Clock — for the Action panel

A Tetris-block clock with animated weather for the **B.K. Light "LED pixel board" 32×32** panel (the one sold by Action, usually controlled by an app over Bluetooth), driven by an **ESP32-S3**. The ESP32 connects to the panel over **Bluetooth (BLE)**, joins your Wi-Fi and draws the time, weather and messages on the panel. It is the version for this panel of the [Tetris Weather Clock](../tetris-weather-clock/) project (HUB75).

> **Important:** the firmware is for the **ESP32-S3** (tested on the Waveshare ESP32-S3-AUDIO-Board). With a classic ESP32 WROOM, Wi-Fi and Bluetooth together froze the board after a few minutes.

## Install from the browser (no Arduino IDE)

**[➡ Install page](https://bancolab70.github.io/ESP32_sketch/bk-light-weather-clock/web/)** — from Chrome or Edge on a computer, with the ESP32-S3 connected over USB. If you open it as a file, use `web/avvia-installer.command` (Mac) or `web/avvia-installer.bat` (Windows).

First close the B.K. Light app on your phone: the panel accepts only one Bluetooth connection at a time.

## First start

1. Connect to the Wi-Fi network `OrologioBK` (password `orologiobk`): the setup page opens (otherwise go to `192.168.4.1`). Choose your network and language.
2. The `LED_BLE_…` panel is found automatically; the IP address scrolls on the panel.
3. Open `http://bkclock.local` (or the IP) from your phone or PC.

## Features

- **Tetris-block time**: big digits made of real pieces that fall and stack, random colors.
- **Animated weather** (Open-Meteo) for several cities: the first with big time + weather, the others with local time, animated icon, temperature and humidity (sun, moon and stars, clouds, fog, rain, snow, thunderstorm).
- **7 clock styles** besides Tetris: digital (big, seven-segment, with seconds, full-screen hours and minutes) and analog (classic, minimal, with date), with **4 digit fonts** and **custom colors**.
- **4-day forecast** of the main city, on a four-corner page with day, animated icon, high and low. It starts from the day after the weather page; it can be turned off.
- **Panel clock**: the panel shows the time with its built-in clock and keeps doing so even if the ESP32 is switched off; use it always or only in a time window (for example at night).
- **Updates from the browser**: the board checks for a new version by itself and installs it with one button, no cable; you can also upload a `.bin` file by hand, even of an older version.
- **Scrolling messages** with text, color and size; **emoji and images** (also animated GIFs) with frame time, scroll or fixed, and adjustable seconds. Messages can be **edited** and always have a **preview** in the web page.
- **Background** color with **independent brightness**, panel brightness with a night time window.
- **Live view** `http://bkclock.local/live`: the animated panel for a monitor, Android or the web (tap for full screen).
- **Several chained panels** (up to 4: 1, 2, 3, 4 in a row or 2×2), chosen and assigned from the web page, either **cloned** (every panel shows the same screen, the default) or **joined** into one big screen, with time, weather, forecast and power pages drawn for two panels side by side (new in 1.7.26). The panels update together. *Tested with two real panels; not yet with three or four.*
- **Home Assistant, power use and Alexa** (new in 1.7): live power use on the panel with meter limits, light and style controlled from Home Assistant, and **Alexa** that sees the board as a Philips Hue lamp (see [Home Assistant, power use and Alexa](#home-assistant-power-use-and-alexa)).
- **RGB LED on the board** with status colors and brightness adjustable from the web page, Home Assistant and Alexa.
- Change Wi-Fi network from the web page, restart without losing the Wi-Fi, emergency hotspot, 5 languages (Italiano, English, español, français, Deutsch), BOOT button to reset the Wi-Fi.

## What it looks like

Faithful reconstructions of the firmware drawing (same font, positions and colors); on the real panel the colors depend on the model. The web interface screenshots are in Italian.

| Weather (main city) | Other cities: time and weather |
|---|---|
| ![Weather](docs/pannello-meteo.png) | ![Cities](docs/pannello-citta.png) |

| Thunderstorm (lightning) | Scrolling message |
|---|---|
| ![Thunderstorm](docs/pannello-temporale.png) | ![Message](docs/pannello-messaggio.png) |

4-day forecast (Wed, Thu, Fri, Sat; rain, partly cloudy, clear, snow), with moving icons:

| Forecast page | Animated |
|---|---|
| ![Forecast](docs/pannello-previsioni.png) | ![Animated forecast](docs/previsioni-animate.gif) |

Animated icons (day on top, night below):

![Animated icons](docs/icone-meteo-animate.gif)

Web configuration page:

![Web interface](docs/interfaccia-web.png)

## Home Assistant, power use and Alexa

Open `http://bkclock.local/ha` (or from the settings page): you do everything there, without touching the firmware.

![Home Assistant page](docs/pagina-home-assistant.png)

1. **Meter limits**: daytime limit (default 3.3 kW) and limit for 23:30-07:00, Sundays and Italian public holidays (default 6 kW). When power use goes above 85% of the limit, the power page jumps ahead of the others. Above 100% of the limit the **alarm** starts: the page stays fixed for 1 minute with a red frame and white digits flashing on a black background, then the panel goes back to the other pages and, if power use is still over the limit, the alarm returns after another minute. On the same page you choose how many seconds the power page stays on (default 8, and 20 when power use is above 85%).
2. **Home Assistant**: enter your sensors (power in W and kWh for the day); the page generates the YAML to copy into `configuration.yaml` or a package. It uses `bkclock.local`, so no fixed IP is needed. The file creates the light "Pannello BK Clock", the light "LED scheda BK Clock", the style selector (0-7), the message field and the restart button, plus the automations that send power use to the panel every 10 seconds and the scrolling messages.
3. **Power use on the panel**: a dedicated page shows live kW on a half-circle gauge against the limit (green, orange, red), with a moving sine wave below between two dashed lines (taller with more power use); under the digits the label switches every 4 seconds between "kW" and today's kWh; it appears only if the data is recent (less than 30 seconds).
4. **Alexa**: the board shows up as three Philips Hue lamps ("Pannello orologio" to switch the panel on/off and set its brightness, "Stile orologio" to choose the style with the brightness, "LED scheda" for the LED). Choose the names on the page, then say *"Alexa, discover devices"*. It works with Echo devices that have the built-in Hue hub; for the others you need a bridge such as Home Assistant Cloud.
5. **API for DIY**: `POST /api/ha/power?w=&kwh=`, `POST /api/ha/cmd?on=0|1&br=&style=&msg=`, `POST /api/ha/led?br=0..100`, `GET /api/ha/state`, `GET|POST /api/ha/limits`, `GET|POST /api/ha/alexa`, `POST /api/reboot`.

Here is how the section looks in Home Assistant (panel light, board LED, power use, style and message):

![Home Assistant dashboard](docs/dashboard-home-assistant.png)

Presentation video of what is new in 1.7 (36 seconds): [docs/bk-light-clock-1.7.mp4](docs/bk-light-clock-1.7.mp4).

### Board LED

The RGB LED (GPIO48 on DevKitC-1 v1.0, GPIO38 on v1.1: the firmware drives both) shows the status: **red** no Wi-Fi, **orange** Wi-Fi connected but panel not connected, **green** panel connected, **blue** network traffic. Brightness (default 20%) can be set from `/ha`, from the light "LED scheda BK Clock" in Home Assistant or from Alexa; at 0% it stays off. The value is saved.

## How to use it

Everything is set from the web page `http://bkclock.local` (or the IP that scrolls on the panel).

### Clock style

In *Settings*, the **Clock style** menu changes the time page (Tetris is the default). Under the menu there are **thumbnails**: tap one to choose it; at the bottom of the card a **simulation** shows the clock as it will look on the panel, with the time of your phone or computer, and it updates immediately when you change style, font, colors or 12/24 hours (Tetris, which is animated on the panel, is a still drawing in the simulation):

![Clock styles](docs/stili-orologio.png)

- **Digit font**: Standard blocks, Thin, Bold or Italic. It applies to the digital styles (big, with seconds, full screen); the seven-segment and the analog ones have their own design.
- **Custom colors**: with the box ticked, choose three colors. Color 1 is for the digits and the hour hand, 2 for the minutes and the date, 3 for the seconds and the bar. In the full-screen style the hours use color 1 and the minutes color 2. Without the box each style keeps its default colors. Colors do not apply to Tetris.
- The 12 or 24 hour format and the date language also apply to the new styles. How long the time stays on the panel is set with **Time sec.**.

![Clock style card](docs/scheda-stile-orologio.png)

More fonts and colors (left: big digital clock, right: full-screen clock):

![Fonts and colors](docs/caratteri-e-colori.png)

### 4-day forecast

The page appears by itself after the weather of the main city and shows the 4 days **after today** (Saturday and Sunday in orange). In *Settings* the **4-day forecast sec.** field sets how long it stays: put **0** to hide it, or set **Previsioni** (forecast) to **Disattivate** (off). Temperatures follow the chosen unit (°C or °F) and the days follow the language. With cloned panels the page appears on each one; with two panels joined in a row the 4 days are shown side by side in columns.

### Panel clock

In the **Panel clock** card choose the mode and press **Apply**:

- **Normal**: Tetris and weather, as before.
- **Always panel clock**: the ESP32 sends the exact time and the panel shows its own clock, even after power to the ESP32 is removed.
- **Only in a time window**: for example from 22 to 7; outside the window it goes back to Tetris and weather.

The **Style** field is the number of the panel clock (7 is the default; try the other numbers by hand). If you remove power from the ESP32 while it shows Tetris, the panel stays on the last image: to have it on the clock, first set "Always panel clock".

![Panel clock card](docs/scheda-orologio-pannello.png)

### Update the firmware

The **Firmware update** card shows the installed version and checks by itself every 6 hours (and 60 seconds after power-up) whether there is a new one; it never installs anything without your OK.

1. Press **Check for updates** (or wait for the automatic check).
2. If there is a new version, **Install version X.Y.Z** appears: press it and do not switch off the board.
3. The board downloads the file, restarts by itself and reconnects to the panel; reload the page after about 30 seconds. Your settings are kept.

![Firmware update card](docs/scheda-aggiornamento.png)

### Go back to an earlier version

Old versions are in the [`web/firmware/archivio`](web/firmware/archivio/) folder. Download the file you need from GitHub (open the file and press *Download raw file*), then in the **Firmware update** card open **Or choose the file yourself**, pick the `.bin` and press the upload button. The board restarts with that version.

| Version | File | What's new |
|---|---|---|
| 1.7.22 | [BKLightClock-1.7.22.bin](web/firmware/archivio/BKLightClock-1.7.22.bin) | New bancolab70 GitHub address and an update check with a time limit (1.7.26 adds cloned or joined panels kept in sync, pages for two panels and a forecast on/off switch) |
| 1.7.21 | [BKLightClock-1.7.21.bin](web/firmware/archivio/BKLightClock-1.7.21.bin) | GitHub version list in the web page and updates even with low memory (in 1.7.22: new bancolab70 GitHub address and an update check with a time limit) |
| 1.7.18 | [BKLightClock-1.7.18.bin](web/firmware/archivio/BKLightClock-1.7.18.bin) | Background visible in the power half-circle (1.7.21 adds the GitHub version list in the web page and updates even with little free memory) |
| 1.7.17 | [BKLightClock-1.7.17.bin](web/firmware/archivio/BKLightClock-1.7.17.bin) | Over-limit alarm and adjustable times (1.7.18 keeps the background color visible in the empty part of the half-circle) |
| 1.7.2 | [BKLightClock-1.7.2.bin](web/firmware/archivio/BKLightClock-1.7.2.bin) | Power page with half-circle, waves and the day's kWh (1.7.17 adds the over-limit alarm, adjustable times, a sharp wave) |
| 1.7.1 | [BKLightClock-1.7.1.bin](web/firmware/archivio/BKLightClock-1.7.1.bin) | Fixed the colors of the power gauge (1.7.2 turns the circle into a half-circle with waves and the day's kWh) |
| 1.7.0 | [BKLightClock-1.7.0.bin](web/firmware/archivio/BKLightClock-1.7.0.bin) | Home Assistant, power use, Alexa, RGB LED (the gradient colors of the power gauge were wrong: fixed in 1.7.1) |
| 1.3.3 | [BKLightClock-1.3.3.bin](web/firmware/archivio/BKLightClock-1.3.3.bin) | More stable Wi-Fi: picks the access point with the best signal and no longer restarts because of a router check |
| 1.3.1 | [BKLightClock-1.3.1.bin](web/firmware/archivio/BKLightClock-1.3.1.bin) | Thumbnails and simulation of the styles in the web page |
| 1.3.0 | [BKLightClock-1.3.0.bin](web/firmware/archivio/BKLightClock-1.3.0.bin) | 7 clock styles, custom fonts and colors |
| 1.2.1 | [BKLightClock-1.2.1.bin](web/firmware/archivio/BKLightClock-1.2.1.bin) | Animated icons in the forecast |
| 1.2.0 | [BKLightClock-1.2.0.bin](web/firmware/archivio/BKLightClock-1.2.0.bin) | 4-day forecast |
| 1.1.0 | [BKLightClock-1.1.0.bin](web/firmware/archivio/BKLightClock-1.1.0.bin) | Browser update, panel clock, real time in the connection |

Note: use the `BKLightClock-*.bin` files (program only), not `bk-light-clock-esp32s3.bin`, which is the merged file of the browser installer. All archived versions have the update page, so you can switch between them from the browser. If an old version does not recognize a new setting, it ignores it and the rest keeps working.

## Build from source (Arduino IDE)

Folder `BKLightClock/` (the code is in `app.cpp`, `pages.h` and `HaPage.h`, the Home Assistant page).

- **Espressif esp32 core 2.0.17**, board **ESP32S3 Dev Module**
- USB CDC On Boot: *Enabled*; Flash 16 MB; partitions *16M Flash (3MB APP/9.9MB FATFS)*; PSRAM *OPI PSRAM*; upload 921600
- Libraries: WiFiManager (tzapu), ArduinoJson, plus those included in the core (BLE, FFat, ESPmDNS…)
- With a board with less flash/PSRAM, adapt the partitions and PSRAM options.

## Panel protocol

The panel exposes the service `0000fa02-…` (write) and the notification `0000fa03-…`. After the handshake `08 00 01 80 HH MM SS 00` (with the current time) / `04 00 05 80`, each frame is a 32×32 PNG (15-byte header with CRC) sent in blocks; the firmware resends it every 3 s, otherwise the panel goes back to its own animation. For the panel clock the command is `0B 00 06 01 <style> 01 01 <year> <month> <day> <weekday> 00`, given after the handshake time.

## ☕ Buy me a coffee

The project is free for noncommercial use. If you like it and want to support it, you can buy me a coffee with PayPal (postamiaok@gmail.com): [☕ Buy me a coffee](https://www.paypal.com/donate/?business=postamiaok%40gmail.com&no_recurring=0&item_name=Offrimi+un+caff%C3%A8+-+B.K.+Light+Clock&currency_code=EUR). It is a free, voluntary donation and does not change the license.

## License

Free for personal, hobby, study and other noncommercial use ([PolyForm Noncommercial 1.0.0](LICENSE)). If you want to include it in a product you sell, a commercial license is required: **USD 1.00 for each product sold**, see [COMMERCIAL.md](COMMERCIAL.md). Contact: bancolab70@gmail.com. Third-party notices in [NOTICE.md](NOTICE.md).

## Credits

Weather: [Open-Meteo.com](https://open-meteo.com/). Inspired by WifiTetrisClock by Brian Lough.
