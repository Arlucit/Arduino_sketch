# B.K. Light Clock — per il pannello Action

Orologio a blocchi Tetris con meteo animato per il pannello **B.K. Light "LED pixel board" 32×32** (quello venduto da Action, controllato di solito da app via Bluetooth), pilotato da un **ESP32-S3**. L'ESP32 si collega al pannello via **Bluetooth (BLE)**, si collega al tuo WiFi e disegna sul pannello ora, meteo e messaggi. È la versione per questo pannello del progetto [Tetris Weather Clock](../tetris-weather-clock/) (HUB75).

> **Importante:** il firmware è per **ESP32-S3** (provato sulla Waveshare ESP32-S3-AUDIO-Board). Con un ESP32 WROOM classico, WiFi e Bluetooth insieme bloccavano la scheda dopo pochi minuti.

## Installazione da browser (senza Arduino IDE)

**[➡ Pagina di installazione](https://arlucit.github.io/Arduino_sketch/bk-light-weather-clock/web/)** — da Chrome o Edge su computer, con l'ESP32-S3 collegato via USB. Se aperta come file, usa `web/avvia-installer.command` (Mac) o `web/avvia-installer.bat` (Windows).

Prima chiudi l'app B.K. Light sul telefono: il pannello accetta un solo collegamento Bluetooth alla volta.

## Primo avvio

1. Collegati alla rete WiFi `OrologioBK` (password `orologiobk`): si apre la configurazione (altrimenti `192.168.4.1`). Scegli la tua rete e la lingua.
2. Il pannello `LED_BLE_…` viene trovato da solo; sul pannello scorre l'indirizzo IP.
3. Apri `http://bkclock.local` (o l'IP) dal telefono o dal PC.

## Funzioni

- **Ora a blocchi Tetris**: cifre grandi fatte di pezzi veri che cadono e si impilano, colori casuali.
- **Meteo animato** (Open-Meteo) per più città: la prima con ora grande + meteo, le altre con ora locale, icona animata, temperatura e umidità (sole, luna e stelle, nuvole, nebbia, pioggia, neve, temporale).
- **Messaggi scorrevoli** con testo, colore e dimensione; **emoji e immagini** (anche GIF animate) con tempo per fotogramma, scorrimento o fisso e secondi regolabili. I messaggi si possono **modificare** e hanno sempre l'**anteprima** nella pagina web.
- **Sfondo** a colore con **luminosità indipendente**, luminosità del pannello con fascia notturna a orari.
- **Vista live** `http://bkclock.local/live`: il pannello animato per un monitor, Android o web (tocca per lo schermo intero).
- **Più pannelli concatenati** (fino a 4: 1, 2, 3, 4 in fila oppure 2×2), scelti e assegnati dalla pagina web, con contenuto come un'unica immagine grande. *Funzione sperimentale: la parte di codice è completa, ma non è stata provata con più pannelli reali.*
- Cambio rete WiFi dalla pagina web, riavvio senza perdere il WiFi, hotspot di emergenza, 5 lingue (italiano, English, español, français, Deutsch), tasto BOOT per reimpostare il WiFi.

## Come appare

Ricostruzioni fedeli del disegno del firmware (stesso font, stesse posizioni e colori); sul pannello reale i colori dipendono dal modello.

| Meteo (città principale) | Altre città: ora e meteo |
|---|---|
| ![Meteo](docs/pannello-meteo.png) | ![Città](docs/pannello-citta.png) |

| Temporale (lampo) | Messaggio scorrevole |
|---|---|
| ![Temporale](docs/pannello-temporale.png) | ![Messaggio](docs/pannello-messaggio.png) |

Icone animate (giorno sopra, notte sotto):

![Icone animate](docs/icone-meteo-animate.gif)

Pagina web di configurazione:

![Interfaccia web](docs/interfaccia-web.png)

## Compilare da sorgente (Arduino IDE)

Cartella `BKLightClock/` (tutto il codice è in `app.cpp` e `pages.h`).

- Core **esp32 di Espressif 2.0.17**, scheda **ESP32S3 Dev Module**
- USB CDC On Boot: *Enabled*; Flash 16 MB; partizioni *16M Flash (3MB APP/9.9MB FATFS)*; PSRAM *OPI PSRAM*; upload 921600
- Librerie: WiFiManager (tzapu), ArduinoJson, più quelle incluse nel core (BLE, FFat, ESPmDNS…)
- Con una scheda con meno flash/PSRAM adatta partizioni e opzioni PSRAM.

## Protocollo del pannello

Il pannello espone il servizio `0000fa02-…` (scrittura) e la notifica `0000fa03-…`. Dopo il handshake `08 00 01 80 0E 06 32 00` / `04 00 05 80`, ogni fotogramma è un PNG 32×32 (header di 15 byte con CRC) inviato a blocchi; il firmware lo rimanda ogni 3 s perché altrimenti il pannello torna alla sua animazione.

## Crediti

Meteo: [Open-Meteo.com](https://open-meteo.com/). Ispirato a WifiTetrisClock di Brian Lough.
