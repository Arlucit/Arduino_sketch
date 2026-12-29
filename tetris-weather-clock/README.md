**Italiano** · [English](README.en.md) · [简体中文](README.zh-CN.md)

# Tetris Weather Clock

Orologio a blocchi Tetris per **ESP32 WROOM** e pannello **HUB75 64×32**, con meteo animato.

**[➡ Pagina di installazione](https://bancolab70.github.io/ESP32_sketch/tetris-weather-clock/web/)** — da Chrome o Edge su computer, con l'ESP32 collegato via USB.

- **Ora grande**: cifre alte 28 pixel e larghe 12, a tratto spesso (griglia 3×7 di blocchi da 4 px), fatte di tetramini veri, ognuno di un colore vivo diverso (rosso, arancio, giallo, verde, ciano, blu, viola) con rilievo marcato. I pezzi cadono uno alla volta, ruotano e si spostano di lato durante la caduta e si impilano a formare la cifra. Quando una cifra cambia, i vecchi pezzi cadono fuori dal pannello.
- **Scorrimento**: il passaggio tra le pagine scorre da destra a sinistra; la velocità si regola dal web (da circa 1,6 s a 0,2 s).
- **Meteo piccolo**: nome della città e del paese in alto (scorre se è lungo), icona animata (sole che ruota, luna e stelle, nuvole, pioggia, neve, temporale, nebbia), termometro e goccia colorati con temperatura e umidità in carattere piccolo.
- **Previsioni a 3 giorni**: per ogni città che scegli (interruttore «3 giorni: sì/no» nella pagina web) una schermata con oggi, domani e dopodomani: sigla del giorno, icona, umidità con %, temperatura massima/minima, nome della città e **ora locale** della città. Non sostituisce il meteo di oggi, che resta sempre
- **Velocità regolabile** dalla pagina web (1–10), con il pulsante «Salva e rigioca l'animazione» per vedere subito l'effetto.
- **Più città**: la prima mostra ora grande + meteo; dalla seconda in poi ogni città ha una sola schermata con meteo e ora locale (max 6, aggiungi/rimuovi/rendi principale dal web)
- **Messaggi scorrevoli**: pagine di testo (colore, dimensione piccola/grande), max 6, gestite dal web
- Velocità regolabili dal web: caduta blocchi, scorrimento tra le pagine, messaggi
- Pagina web di configurazione: città, messaggi, °C/°F, 12/24 ore, luminosità (anche automatica con l'LDR e con fascia notturna a orari), durata delle schermate
- WiFi configurabile dal telefono (portale captive), senza password nel codice
- **Cambio rete WiFi dalla pagina web**: «Cerca reti», scegli la rete (o inserisci una nascosta), password, «Collega». Se la nuova rete non risponde entro 15 secondi il display rimette quella precedente
- Ora via NTP, fuso e ora legale seguiti dalla città scelta
- **5 lingue** (italiano, English, español, français, Deutsch): si sceglie dal menu nel portale WiFi al primo avvio e si cambia in qualsiasi momento dalla pagina web. Cambiano i testi della pagina web, le condizioni meteo e i nomi delle città (arrivano nella lingua scelta)
- **Riavvio dalla pagina web** (senza perdere il WiFi) e **hotspot di emergenza** `TetrisClock` (password `tetrisclock`, indirizzo `192.168.4.1`) attivabile dalla pagina; si accende da solo se il WiFi di casa manca per più di un minuto
- Pagina web compressa e server HTTP a più connessioni, per risposte rapide; in alto mostra il tempo di risposta e la memoria libera
- **8 stili di orologio in piu** (oltre al Tetris, che resta lo stile 0): cifre grandi, sette segmenti, con secondi, analogico, minimale, analogico piccolo, a tutto schermo e **Tetris meteo** (vedi sotto). Si scelgono dalla pagina web con miniature e simulazione dal vivo, con 4 caratteri e colori personalizzabili
- **Tetris meteo (stile 8)**: ora a colori, **nome della città** in alto (scorre se è lungo), icona e temperatura attuali, **un blocco nuovo cade ogni secondo** su una pila che si riempie e si svuota da sola, e tre colonne con **oggi, domani e dopodomani** (nome del giorno nella lingua scelta, icona e temperatura). Si sceglie dalla pagina web con anteprima animata

  ![Tetris meteo](docs/pannello-tetris-meteo.gif)
- **Emoji e immagini** nei messaggi, anche GIF animate (tempo per fotogramma, scorrimento o fisso), con anteprima animata nella pagina web; i messaggi si possono modificare
- **Sfondo** a colore con luminosita' indipendente
- **Vista live** `http://tetrisclock.local/live`: il pannello animato su un monitor o sul telefono (schermo intero con un tocco; usa un po' di memoria finche' e' aperta)
- **Aggiornamento dal browser (OTA)**: la pagina web controlla da sola su GitHub se c'e una versione nuova e la installa con un clic; si puo anche caricare un `.bin` a mano
- **Wi-Fi piu stabile**: si collega all'access point col segnale migliore
- Installazione da browser con un clic (ESP Web Tools)

## Come appare

![Demo del pannello](docs/demo-pannello.gif)

**[▶ Video dimostrativo completo (pannello + interfaccia web)](docs/demo.mp4)** — simulazione fedele del disegno del firmware, non una ripresa del pannello reale.

Le immagini sono ricostruzioni fedeli del disegno del firmware (stesso font, stesse posizioni e colori); sul pannello reale i colori dipendono dal modello. Nella pagina web i dati sono di esempio.

| Ora | Meteo (città principale) |
|---|---|
| ![Ora](docs/pannello-time.png) | ![Meteo](docs/pannello-weather.png) |

| Pioggia | Altre città: meteo e ora insieme |
|---|---|
| ![Pioggia](docs/pannello-rain.png) | ![Città](docs/pannello-city.png) |

| Messaggio scorrevole (grande) |
|---|
| ![Messaggio](docs/pannello-msg.png) |

### Pagine e ordine di rotazione

1. **Ora** grande (blocchi che cadono)
2. **Meteo** della prima città
3. **Previsioni a 3 giorni** della prima città (se attive)
4. **Altre città**, una pagina ciascuna con meteo e ora locale, seguita dalle sue previsioni (se attive)
5. **Messaggi** scorrevoli, uno per pagina

![Previsioni a 3 giorni](docs/pannello-previsioni.png)

### Interfaccia web (`http://tetrisclock.local`, oppure `http://192.168.4.1` dall'hotspot)

![Interfaccia web](docs/interfaccia-web.png)

Dalla pagina si gestiscono: città (aggiungi, rimuovi, rendi principale, previsioni a 3 giorni sì/no per ciascuna), messaggi (testo, colore, dimensione), unità e formato ora, luminosità di giorno e di notte a orari, velocità di caduta, di scorrimento tra le pagine e dei messaggi, durata delle pagine, rete WiFi, hotspot di emergenza (acceso/spento) e riavvio della scheda.

## Consumi, Home Assistant e Alexa (dalla 1.5.0)

- **Consumi in diretta**: una pagina nella rotazione mostra i kW in cifre grandi, una barra a segmenti (verde, ambra, rossa) e i kWh di oggi. Compare solo se Home Assistant manda il dato (valido 90 secondi); se la potenza supera l'85% del limite, la pagina passa subito davanti alle altre.
- **Limiti del contatore**: 3,3 kW di giorno, 6 kW dalle 23:30 alle 7:00, la domenica e nei festivi italiani (compreso il Lunedì dell'Angelo). Si cambiano dalla pagina `http://tetrisclock.local/ha`.
- **Allarme oltre il limite** (dalla 1.5.3): quando la potenza supera il limite in vigore la pagina consumi resta ferma 1 minuto, su sfondo nero con cornice rossa e cifre che lampeggiano tra bianco e colore; poi riprende il giro e, se la potenza è ancora oltre il limite, l'allarme torna dopo un altro minuto.
- **Tempi regolabili e onda** (dalla 1.5.4): dalla pagina `/ha` imposti i secondi della pagina consumi (3-120) e quelli con consumi oltre l'85% del limite; in basso a sinistra scorre una sinusoide che si alza con il consumo.
- **Controllo di rete** (dalla 1.5.3): la scheda controlla da sola che il Wi-Fi funzioni e, se la rete si blocca, si riassocia al router (e come ultima risorsa si riavvia), così i consumi riprendono senza intervento.
- **Home Assistant**: la pagina `/ha` genera il pacchetto YAML da copiare in `/config/packages/tetrisclock.yaml` (luce con luminosità, stile dell'orologio, messaggio giallo scorrevole, riavvio, invio dei consumi). API: `/api/ha/power` (POST `w`, `kwh`), `/api/ha/cmd` (POST `on`, `br`, `style`, `msg`), `/api/ha/state`, `/api/ha/limits`.
- **Alexa**: la scheda si presenta come due lampade Philips Hue («Orologio Tetris» per acceso/spento e luminosità, «Stile Tetris» dove la luminosità sceglie lo stile). Non servono abbonamenti: «Alexa, cerca dispositivi». I nomi si cambiano da `/ha`.
- L'aggiornamento OTA resta disponibile (verificato il controllo versione con Alexa attiva).

## Piedinatura (ESP32-Trinity)

![Schema di collegamento ESP32 WROOM → HUB75](docs/schema-collegamento.png)

| Segnale | GPIO | Segnale | GPIO |
|---|---|---|---|
| R1 | 25 | A | 23 |
| G1 | 26 | B | 19 |
| B1 | 27 | C | 5 |
| R2 | 14 | D | 17 |
| G2 | 12 | E | 18 |
| B2 | 13 | LAT | 4 |
| CLK | 16 | OE | 15 |

LDR opzionale su GPIO 35. I segnali vanno al connettore **HUB75** (IDC 16 poli) del pannello; il GPIO 35 è solo ingresso e serve il partitore con una resistenza. Il pannello va alimentato a **5 V** separatamente (almeno 2–4 A a luminosità alta) con la massa in comune con l'ESP32. Con la scheda ESP32-Trinity il cablaggio è già fatto.

```
ESP32 GPIO   HUB75        ESP32 GPIO   HUB75
25  -> R1                 23 -> A
26  -> G1                 19 -> B
27  -> B1                  5 -> C
14  -> R2                 17 -> D
12  -> G2                 18 -> E (pannelli 64x32 a 1/16 scan: lasciare E collegato anche se non usato)
13  -> B2                  4 -> LAT
16  -> CLK                15 -> OE
```
 Per cambiare i pin modifica i `#define PIN_*` in cima a `src/main.cpp`.

## Installazione automatica da browser

La pagina `web/index.html` installa il firmware con un clic via USB (ESP Web Tools). **Non funziona aprendola con doppio clic**: il browser la blocca perché non arriva da `https://` o da `http://localhost`. Ci sono due modi per aprirla correttamente:

**A. Sul tuo computer (serve Python 3)**
1. Apri la cartella `web`.
2. Windows: doppio clic su `avvia-installer.bat`. Mac/Linux: doppio clic su `avvia-installer.command` (o `./avvia-installer.command` da terminale).
3. Si apre `http://localhost:8000`: collega l'ESP32 con un cavo USB **dati** e premi il pulsante.

**B. Online con GitHub Pages**
1. Nel repository: *Settings → Pages → Build and deployment → Deploy from a branch*, ramo `master`, cartella `/ (root)`.
2. Dopo un minuto la pagina è su `https://NOME-UTENTE.github.io/NOME-REPO/tetris-weather-clock/web/` (per questo repository: https://bancolab70.github.io/ESP32_sketch/tetris-weather-clock/web/).

Requisiti: **Chrome o Edge da computer** (Firefox, Safari e telefoni non supportano la porta seriale del browser) e connessione a internet (la libreria si scarica da `unpkg.com`). Se la porta non compare, installa il driver CP210x o CH340 e prova un altro cavo; se resta su «Connecting» tieni premuto `BOOT`. L'installazione cancella la memoria della scheda e al primo avvio compare il portale WiFi con la scelta della lingua.

## Compilazione con Arduino IDE (consigliata)

La cartella `TetrisWeatherClock/` e' lo sketch pronto: aprila con **File > Apri** il file `TetrisWeatherClock.ino` (i due file `.h` devono restare nella stessa cartella).

1. **Core ESP32**: *Strumenti > Scheda > Gestore schede*, installa **esp32 by Espressif Systems** (consigliata la 2.0.17; se usi la 3.x e compare un errore sui pin I2S, passa alla 2.0.17). Se manca l'URL: *File > Impostazioni > URL aggiuntivi* `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. **Librerie** (*Strumenti > Gestisci librerie*): `ESP32 HUB75 LED MATRIX PANEL DMA Display` (mrcodetastic, 3.0.x), `Adafruit GFX Library` (accetta le dipendenze, es. BusIO), `WiFiManager` (tzapu, 2.0.17), `ArduinoJson` (7.x).
3. **Scheda**: *ESP32 Dev Module*. **Partition Scheme**: *Default 4MB with spiffs*. **Upload Speed** 115200 (a 921600 puo' dare «Unable to verify flash chip connection»).
4. Premi **Carica**. Se resta su "Connecting...", tieni premuto BOOT sull'ESP32.
5. Per la pagina di installazione da browser: *Sketch > Esporta binario compilato*; la cartella `build` contiene bootloader, partizioni e app separati (con il core 2.0.17 non esiste il file `.merged.bin`): `web/firmware/tetris-clock.bin` e' gia' l'immagine unita (bootloader 0x1000, partizioni 0x8000, app 0x10000) compilata con core esp32 2.0.17 e HUB75 3.0.10.

## Compilazione manuale (PlatformIO, alternativa)

```
pio run -t upload
```

## Primo avvio

1. Collegati alla rete WiFi `TetrisClock` (si apre il portale; altrimenti `192.168.4.1`), scegli la tua rete e la **lingua** dal menu «Lingua / Language».
2. Il display fa scorrere l'indirizzo di configurazione. Apri `http://tetrisclock.local` (o l'IP) e imposta la città.

## Se resta su «NTP Sync»

La scheda ha bisogno di internet per l'ora (NTP) e per il meteo. Se il WiFi a cui è collegata non ha internet, o blocca il DNS, il display resta su «NTP Sync». Per vedere cosa succede apri il monitor seriale a 9600 baud: `[WiFi]` mostra IP, router e DNS; `[DNS] ... r=0` significa che i nomi non si risolvono (problema della rete, non della scheda). Collega la scheda a una rete con internet (pulsante «Reimposta WiFi» o hotspot).

## Cambiare rete WiFi

Dalla pagina `http://tetrisclock.local`, scheda «Rete WiFi». Se la nuova rete è diversa da quella del telefono, la pagina smette di rispondere: collega il telefono alla nuova rete e riapri `http://tetrisclock.local` (o l'indirizzo che scorre sul display). La password viaggia in chiaro sulla rete locale, come il resto della pagina, che non ha login. «Reimposta WiFi» cancella la rete salvata e riapre il portale `TetrisClock`.

## Struttura del codice

- `src/main.cpp`: display, meteo, WiFi, API della pagina web
- `src/FastServer.h`: piccolo server HTTP su `esp_http_server` (più connessioni insieme, TCP_NODELAY)
- `src/ui.html`: sorgente della pagina web; `src/WebUI.h` ne è la versione compressa (gzip) incorporata nel firmware. Dopo ogni modifica rigenera l'header: `python3 -c "import gzip;d=gzip.compress(open('src/ui.html','rb').read(),9,mtime=0);open('src/WebUI.h','w').write('#pragma once\n#include <stdint.h>\nstatic const uint8_t INDEX_GZ[] PROGMEM = {'+','.join(map(str,d))+'};\nstatic const unsigned INDEX_GZ_LEN = %d;\n'%len(d))"`
- `src/TetrisEngine.h`: motore dei blocchi (nessuna dipendenza). Divide ogni cifra in pezzi, calcola in anticipo e verifica il percorso di ciascuno (rotazioni, spostamenti, caduta) e lo riproduce a tick
- `src/TextUtil.h`: toglie gli accenti dai nomi di città (il font del pannello è solo ASCII)
- `tools/engine_test.cpp`: test del motore sul computer, senza scheda:
  `g++ -std=c++11 -Isrc tools/engine_test.cpp -o /tmp/engine_test && /tmp/engine_test`

## Regolazioni nel codice

- Velocità: tabella dei millisecondi per tick in `tickMs()` (`main.cpp`)
- Durata dello scorrimento: tabella in `trMs()` in `main.cpp`; colori dei pezzi: `KC` in `main.cpp`
- Posizione delle cifre: `SLOT_X` in `main.cpp`; forma delle cifre: `FONT` in `TetrisEngine.h`
- `DEFAULT_TZ`: fuso usato prima di conoscere la città
- Colori sbagliati o disturbi sul pannello: in `setupDisplay()` prova `mxconfig.clkphase = false;` oppure `mxconfig.driver = HUB75_I2S_CFG::FM6124;`
- Luminosità automatica: l'intervallo di lettura dell'LDR è in `updateBrightness()`

## Note

- In formato 12 ore l'ora resta nelle stesse posizioni (quando l'ora ha una sola cifra, la prima resta vuota) e un piccolo puntino ciano in basso indica il PM.
- Il meteo arriva da [Open-Meteo](https://open-meteo.com/) (nessuna chiave API): sono i dati della città, non di un sensore locale.
- Le richieste HTTPS non verificano il certificato (`setInsecure()`): vanno bene per dati meteo pubblici.

## Licenza · License · 许可

**IT:** gratis per uso non commerciale ([PolyForm Noncommercial 1.0.0](LICENSE)). Per inserirlo in un prodotto venduto serve una licenza commerciale: **1,00 USD per ogni prodotto venduto**, vedi [COMMERCIAL.md](COMMERCIAL.md) (contatto: bancolab70@gmail.com). Avvisi di terze parti: [NOTICE.md](NOTICE.md).

**EN:** free for noncommercial use ([PolyForm Noncommercial 1.0.0](LICENSE)). To include it in a product you sell, a commercial license is required: **USD 1.00 per product sold**, see [COMMERCIAL.md](COMMERCIAL.md) (contact: bancolab70@gmail.com). Third-party notices: [NOTICE.md](NOTICE.md).

**中文：** 非商业使用免费（[PolyForm Noncommercial 1.0.0](LICENSE)）。若要放入你销售的产品中，需要商业许可：**每售出一件产品 1.00 美元**，见 [COMMERCIAL.md](COMMERCIAL.md)（联系：bancolab70@gmail.com）。第三方声明见 [NOTICE.md](NOTICE.md)。（中文翻译仅供参考，以意大利语和英语版本为准。）

## ☕ Offrimi un caffè · Buy me a coffee · 请我喝杯咖啡

Donazione libera e volontaria con PayPal / Free, voluntary donation with PayPal / 通过 PayPal 自愿捐赠：[☕ PayPal](https://www.paypal.com/donate/?business=postamiaok%40gmail.com&no_recurring=0&item_name=Offrimi+un+caff%C3%A8+-+Tetris+Weather+Clock&currency_code=EUR) (postamiaok@gmail.com). Non cambia la licenza / It does not change the license / 不改变许可条款.

## Versioni

Le versioni vecchie sono in [`web/firmware/archivio`](web/firmware/archivio/).

| Versione | Novita |
|---|---|
| 1.5.6 | Nuovo indirizzo GitHub (bancolab70) per gli aggiornamenti e controllo aggiornamenti con tempo massimo: non resta più bloccato su «Controllo in corso». Va installata una volta via cavo se la scheda ha una versione precedente |
| 1.5.5 | Elenco delle versioni GitHub nella pagina web: si sceglie e si installa senza scaricare file. Aggiornabile via OTA dalla 1.3.0 |
| 1.5.4 | Tempi della pagina consumi regolabili dal web e onda in movimento sulla pagina consumi. Aggiornabile via OTA dalla 1.5.0 |
| 1.5.3 | Allarme oltre il limite del contatore (pagina ferma 1 minuto, cornice rossa lampeggiante su nero) e controllo di rete contro i blocchi del Wi-Fi. Aggiornabile via OTA dalla 1.5.0 |
| 1.5.0 | Consumi in diretta sul pannello (kW, barra a segmenti, kWh), limiti del contatore 3,3/6 kW, pagina `/ha` con pacchetto Home Assistant (luce, stile, messaggi, riavvio) e Alexa (due lampade Hue). Aggiornabile via OTA dalla 1.4.0 |
| 1.4.0 | Nuovo stile di orologio 8 «Tetris meteo»: blocchi che scendono ogni secondo, nome della città, meteo e previsioni di 3 giorni sul display, con anteprima animata nella pagina web. Aggiornabile via OTA dalla 1.3.0 |
| 1.3.0 | Emoji, immagini e GIF animate nei messaggi, modifica e anteprima dei messaggi, colore di sfondo, vista live `/live`. Nuovo schema partizioni (app 1,5 MB, 896 KB per le immagini) |
| 1.2.0 | 7 stili di orologio, aggiornamento OTA dal browser, Wi-Fi sul segnale migliore. Schema partizioni "Minimal SPIFFS" (con OTA) |
| 1.1.0 | Versione precedente (aggiornabile solo via USB) |

**Nota:** dalla 1.3.0 lo schema delle partizioni è quello del file `partitions.csv` (nella cartella dello sketch). Il passaggio dalla 1.1.0 o dalla 1.2.0 alla 1.3.0 va fatto via USB con la pagina di installazione, perché cambia la mappa della flash. Alimenta il pannello con un alimentatore 5 V dedicato (almeno 4 A): con la sola USB la scheda va in brownout.
