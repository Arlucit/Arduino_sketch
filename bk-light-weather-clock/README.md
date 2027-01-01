**Italiano** · [English](README.en.md) · [简体中文](README.zh-CN.md)

# B.K. Light Clock — per il pannello Action

Orologio a blocchi Tetris con meteo animato per il pannello **B.K. Light "LED pixel board" 32×32** (quello venduto da Action, controllato di solito da app via Bluetooth), pilotato da un **ESP32-S3**. L'ESP32 si collega al pannello via **Bluetooth (BLE)**, si collega al tuo WiFi e disegna sul pannello ora, meteo e messaggi. È la versione per questo pannello del progetto [Tetris Weather Clock](../tetris-weather-clock/) (HUB75).

> **Importante:** il firmware è per **ESP32-S3** (provato sulla Waveshare ESP32-S3-AUDIO-Board). Con un ESP32 WROOM classico, WiFi e Bluetooth insieme bloccavano la scheda dopo pochi minuti.

## Installazione da browser (senza Arduino IDE)

**[➡ Pagina di installazione](https://bancolab70.github.io/ESP32_sketch/bk-light-weather-clock/web/)** — da Chrome o Edge su computer, con l'ESP32-S3 collegato via USB. Se aperta come file, usa `web/avvia-installer.command` (Mac) o `web/avvia-installer.bat` (Windows).

Prima chiudi l'app B.K. Light sul telefono: il pannello accetta un solo collegamento Bluetooth alla volta.

## Primo avvio

1. Collegati alla rete WiFi `OrologioBK` (password `orologiobk`): si apre la configurazione (altrimenti `192.168.4.1`). Scegli la tua rete e la lingua.
2. Il pannello `LED_BLE_…` viene trovato da solo; sul pannello scorre l'indirizzo IP.
3. Apri `http://bkclock.local` (o l'IP) dal telefono o dal PC.

## Funzioni

- **Ora a blocchi Tetris**: cifre grandi fatte di pezzi veri che cadono e si impilano, colori casuali.
- **Meteo animato** (Open-Meteo) per più città: la prima con ora grande + meteo, le altre con ora locale, icona animata, temperatura e umidità (sole, luna e stelle, nuvole, nebbia, pioggia, neve, temporale).
- **7 stili di orologio** oltre al Tetris: digitali (grande, sette segmenti, con secondi, solo ore e minuti a tutto schermo) e analogici (classico, minimale, con data), con **4 caratteri** per le cifre e **colori personalizzabili**.
- **Previsioni dei prossimi 4 giorni** della città principale, in una pagina a quattro angoli con giorno, icona animata, massima e minima. Parte dal giorno dopo quello della pagina meteo; si può spegnere.
- **Orologio del pannello**: il pannello mostra l'ora con il suo orologio interno e continua a farlo anche se l'ESP32 viene spento; si può usare sempre o solo in una fascia oraria (per esempio di notte).
- **Aggiornamenti dal browser**: la scheda controlla da sola se c'è una versione nuova e la installa con un tasto, senza cavo; si può anche caricare a mano un file `.bin`, anche di una versione precedente.
- **Messaggi scorrevoli** con testo, colore e dimensione; **emoji e immagini** (anche GIF animate) con tempo per fotogramma, scorrimento o fisso e secondi regolabili. I messaggi si possono **modificare** e hanno sempre l'**anteprima** nella pagina web.
- **Sfondo** a colore con **luminosità indipendente**, luminosità del pannello con fascia notturna a orari.
- **Vista live** `http://bkclock.local/live`: il pannello animato per un monitor, Android o web (tocca per lo schermo intero).
- **Più pannelli concatenati** (fino a 4: 1, 2, 3, 4 in fila oppure 2×2), scelti e assegnati dalla pagina web, che possono essere **clonati** (ogni pannello mostra la stessa schermata, scelta predefinita) o **uniti** in un unico schermo grande, con ora, meteo, previsioni e consumi disegnati per due pannelli affiancati (novità 1.7.26). I pannelli si aggiornano insieme. *Provato con due pannelli reali; con tre o quattro non ancora.*
- **Home Assistant, consumi e Alexa** (novità 1.7): consumi in diretta sul pannello con limiti del contatore, luce e stile controllabili da Home Assistant, e **Alexa** che vede la scheda come lampada Philips Hue (vedi [Home Assistant, consumi e Alexa](#home-assistant-consumi-e-alexa)).
- **LED RGB della scheda** con colori di stato e luminosità regolabile da pagina web, Home Assistant e Alexa.
- Cambio rete WiFi dalla pagina web, riavvio senza perdere il WiFi, hotspot di emergenza, 5 lingue (italiano, English, español, français, Deutsch), tasto BOOT per reimpostare il WiFi.

## Come appare

Ricostruzioni fedeli del disegno del firmware (stesso font, stesse posizioni e colori); sul pannello reale i colori dipendono dal modello.

| Meteo (città principale) | Altre città: ora e meteo |
|---|---|
| ![Meteo](docs/pannello-meteo.png) | ![Città](docs/pannello-citta.png) |

| Temporale (lampo) | Messaggio scorrevole |
|---|---|
| ![Temporale](docs/pannello-temporale.png) | ![Messaggio](docs/pannello-messaggio.png) |

Previsioni dei 4 giorni (mer, gio, ven, sab; pioggia, poco nuvoloso, sereno, neve), con le icone che si muovono:

| Pagina previsioni | Animata |
|---|---|
| ![Previsioni](docs/pannello-previsioni.png) | ![Previsioni animate](docs/previsioni-animate.gif) |

Icone animate (giorno sopra, notte sotto):

![Icone animate](docs/icone-meteo-animate.gif)

Pagina web di configurazione:

![Interfaccia web](docs/interfaccia-web.png)

## Home Assistant, consumi e Alexa

Apri `http://bkclock.local/ha` (o dalla pagina delle impostazioni): da lì fai tutto, senza toccare il firmware.

![Pagina Home Assistant](docs/pagina-home-assistant.png)

1. **Limiti del contatore**: limite di giorno (di serie 3,3 kW) e limite per le fasce 23:30-07:00, domenica e festivi italiani (di serie 6 kW). Quando i consumi superano l'85% del limite la pagina dei consumi passa davanti alle altre. Oltre il 100% del limite scatta l'**allarme**: la pagina resta ferma 1 minuto con cornice rossa e cifre bianche che lampeggiano su sfondo nero, poi riprende il giro e, se i consumi sono ancora oltre il limite, torna dopo un altro minuto. Nella stessa pagina scegli per quanti secondi la pagina consumi resta visibile (di serie 8, e 20 con i consumi oltre l'85%).
2. **Home Assistant**: indica i tuoi sensori (potenza in W e kWh del giorno); la pagina genera il file YAML da copiare in `configuration.yaml` o in un package. Usa `bkclock.local`, quindi non serve un IP fisso. Il file crea la luce "Pannello BK Clock", la luce "LED scheda BK Clock", il selettore dello stile (0-7), il campo messaggio e il tasto di riavvio, più le automazioni che mandano al pannello i consumi ogni 10 secondi e i messaggi scorrevoli.
3. **Consumi sul pannello**: una pagina dedicata mostra i kW in diretta su un semicerchio rispetto al limite (verde, arancione, rosso), con sotto una sinusoide in movimento tra due righe tratteggiate (più alta con più consumo); sotto le cifre la scritta alterna ogni 4 secondi "kW" e i kWh consumati oggi; compare solo se i dati sono recenti (meno di 30 secondi).
4. **Alexa**: la scheda si presenta come tre lampade Philips Hue ("Pannello orologio" per accendere/spegnere e regolare la luminosità del pannello, "Stile orologio" per scegliere lo stile con la luminosità, "LED scheda" per il LED). Scegli i nomi nella pagina, poi di' *"Alexa, cerca dispositivi"*. Funziona con gli Echo che hanno l'hub Hue integrato; con gli altri serve un ponte come Home Assistant Cloud.
5. **API per chi vuole farsi da solo**: `POST /api/ha/power?w=&kwh=`, `POST /api/ha/cmd?on=0|1&br=&style=&msg=`, `POST /api/ha/led?br=0..100`, `GET /api/ha/state`, `GET|POST /api/ha/limits`, `GET|POST /api/ha/alexa`, `POST /api/reboot`.

Così appare la sezione in Home Assistant (luce del pannello, LED della scheda, consumi, stile e messaggio):

![Dashboard Home Assistant](docs/dashboard-home-assistant.png)

Video di presentazione delle novità della 1.7 (36 secondi; la pagina dei consumi è disegnata come appare sul pannello, verificata con un fotogramma vero): [docs/bk-light-clock-1.7.mp4](docs/bk-light-clock-1.7.mp4). 

### LED della scheda

Il LED RGB (GPIO48 sulle DevKitC-1 v1.0, GPIO38 sulla v1.1: il firmware pilota entrambi) indica lo stato: **rosso** senza Wi-Fi, **arancione** Wi-Fi collegato ma pannello non collegato, **verde** pannello collegato, **blu** traffico di rete. La luminosità (di serie 20%) si regola da `/ha`, dalla luce "LED scheda BK Clock" in Home Assistant o da Alexa; a 0% resta spento. Il valore resta salvato.

## Come si usa

Tutto si imposta dalla pagina web `http://bkclock.local` (o dall'IP che scorre sul pannello).

### Stile dell'orologio

Nelle *Impostazioni* il menu **Stile dell'orologio** cambia la pagina dell'ora (il Tetris resta il predefinito). Sotto il menu ci sono le **miniature**: toccane una per sceglierla; in fondo alla scheda una **simulazione** mostra l'orologio come verrà sul pannello, con l'ora del telefono o del computer, e si aggiorna subito quando cambi stile, carattere, colori o 12/24 ore (il Tetris, che sul pannello è animato, nella simulazione è un disegno fisso):

![Stili dell'orologio](docs/stili-orologio.png)

- **Carattere delle cifre**: Standard a blocchi, Sottile, Grassetto o Corsivo. Vale per gli stili digitali (grande, con secondi, tutto schermo); il sette segmenti e gli analogici hanno un disegno loro.
- **Colori personalizzati**: con la casella accesa scegli tre colori. Il colore 1 è per le cifre e la lancetta delle ore, il 2 per i minuti e la data, il 3 per i secondi e la barra. Nello stile a tutto schermo le ore usano il colore 1 e i minuti il 2. Senza la casella restano i colori di partenza di ogni stile. I colori non valgono per il Tetris.
- Il formato 12 o 24 ore e la lingua della data valgono anche per i nuovi stili. Quanto resta l'ora sul pannello si regola con **Sec. ora**.

![Scheda stile dell'orologio](docs/scheda-stile-orologio.png)

Altri caratteri e colori (a sinistra l'orologio digitale grande, a destra quello a tutto schermo):

![Caratteri e colori](docs/caratteri-e-colori.png)

### Previsioni dei 4 giorni

La pagina compare da sola dopo il meteo della città principale e mostra i 4 giorni **successivi a oggi** (sabato e domenica in arancione). Nelle *Impostazioni* il campo **Sec. previsioni 4 giorni** dice quanto resta: metti **0** per non mostrarla, oppure scegli **Previsioni: Disattivate**. Le temperature seguono l'unità scelta (°C o °F) e i giorni la lingua. Con i pannelli clonati la pagina compare su ognuno; con due pannelli uniti in fila i 4 giorni sono affiancati in colonne.

### Orologio del pannello

Nella scheda **Orologio del pannello** scegli il modo e premi **Applica**:

- **Normale**: Tetris e meteo, come prima.
- **Sempre orologio del pannello**: l'ESP32 manda l'ora esatta e il pannello mostra il suo orologio, anche dopo aver tolto la corrente all'ESP32.
- **Solo in una fascia oraria**: per esempio dalle 22 alle 7; fuori fascia torna a Tetris e meteo.

Il campo **Stile** è il numero dell'orologio del pannello (il 7 è quello di partenza; gli altri numeri si provano a mano). Se togli la corrente all'ESP32 mentre mostra il Tetris, il pannello resta sull'ultima immagine: per averlo sull'orologio imposta prima "Sempre orologio del pannello".

![Scheda orologio del pannello](docs/scheda-orologio-pannello.png)

### Aggiornare il firmware

La scheda **Aggiornamento firmware** mostra la versione installata e controlla da sola ogni 6 ore (e 60 secondi dopo l'accensione) se ce n'è una nuova; non installa mai niente senza il tuo OK.

1. Premi **Cerca aggiornamenti** (oppure aspetta il controllo automatico).
2. Se c'è una versione nuova compare **Installa la versione X.Y.Z**: premilo e non spegnere la scheda.
3. La scheda scarica il file, si riavvia da sola e si ricollega al pannello; ricarica la pagina dopo circa 30 secondi. Le impostazioni restano.

![Scheda aggiornamento firmware](docs/scheda-aggiornamento.png)

### Tornare a una versione precedente

Le versioni vecchie sono nella cartella [`web/firmware/archivio`](web/firmware/archivio/). Scarica il file che ti serve da GitHub (apri il file e premi *Download raw file*), poi nella scheda **Aggiornamento firmware** apri **Oppure scegli tu il file**, scegli il `.bin` e premi il pulsante di caricamento. La scheda si riavvia con quella versione.

| Versione | File | Novità |
|---|---|---|
| 1.7.22 | [BKLightClock-1.7.22.bin](web/firmware/archivio/BKLightClock-1.7.22.bin) | Nuovo indirizzo GitHub bancolab70 e controllo aggiornamenti con tempo massimo (in 1.7.26: pannelli clonati o uniti e sincronizzati, pagine per due pannelli, previsioni disattivabili) |
| 1.7.21 | [BKLightClock-1.7.21.bin](web/firmware/archivio/BKLightClock-1.7.21.bin) | Elenco delle versioni GitHub nella pagina web e aggiornamento anche con poca memoria (in 1.7.22: nuovo indirizzo GitHub bancolab70 e controllo aggiornamenti con tempo massimo) |
| 1.7.18 | [BKLightClock-1.7.18.bin](web/firmware/archivio/BKLightClock-1.7.18.bin) | Sfondo visibile nel semicerchio dei consumi (in 1.7.21: elenco delle versioni GitHub nella pagina web e aggiornamento anche con poca memoria) |
| 1.7.17 | [BKLightClock-1.7.17.bin](web/firmware/archivio/BKLightClock-1.7.17.bin) | Allarme oltre il limite e tempi regolabili (in 1.7.18: lo sfondo colorato resta visibile nella parte vuota del semicerchio) |
| 1.7.2 | [BKLightClock-1.7.2.bin](web/firmware/archivio/BKLightClock-1.7.2.bin) | Consumi con semicerchio, onde e kWh del giorno (in 1.7.17: allarme oltre il limite, tempi regolabili, onda nitida) |
| 1.7.1 | [BKLightClock-1.7.1.bin](web/firmware/archivio/BKLightClock-1.7.1.bin) | Corretti i colori dell'indicatore dei consumi (in 1.7.2 il cerchio diventa semicerchio con onde e kWh del giorno) |
| 1.7.0 | [BKLightClock-1.7.0.bin](web/firmware/archivio/BKLightClock-1.7.0.bin) | Home Assistant, consumi, Alexa, LED RGB (nell'indicatore dei consumi i colori del gradiente erano sbagliati: corretto in 1.7.1) |
| 1.3.3 | [BKLightClock-1.3.3.bin](web/firmware/archivio/BKLightClock-1.3.3.bin) | Wi-Fi piu stabile: sceglie l'access point col segnale migliore e non si riavvia piu per un controllo del router |
| 1.3.1 | [BKLightClock-1.3.1.bin](web/firmware/archivio/BKLightClock-1.3.1.bin) | Miniature e simulazione degli stili nella pagina web |
| 1.3.0 | [BKLightClock-1.3.0.bin](web/firmware/archivio/BKLightClock-1.3.0.bin) | 7 stili di orologio, caratteri e colori personalizzabili |
| 1.2.1 | [BKLightClock-1.2.1.bin](web/firmware/archivio/BKLightClock-1.2.1.bin) | Icone animate nelle previsioni |
| 1.2.0 | [BKLightClock-1.2.0.bin](web/firmware/archivio/BKLightClock-1.2.0.bin) | Previsioni dei 4 giorni |
| 1.1.0 | [BKLightClock-1.1.0.bin](web/firmware/archivio/BKLightClock-1.1.0.bin) | Aggiornamento dal browser, orologio del pannello, ora vera nel collegamento |

Attenzione: usa i file `BKLightClock-*.bin` (solo il programma), non `bk-light-clock-esp32s3.bin` che è il file unito dell'installer da browser. Le versioni in archivio hanno tutte la pagina di aggiornamento, quindi si può passare da una all'altra dal browser. Se una versione vecchia non riconosce una impostazione nuova, la ignora e il resto continua a funzionare.

## Compilare da sorgente (Arduino IDE)

Cartella `BKLightClock/` (il codice è in `app.cpp`, `pages.h` e `HaPage.h`, la pagina di Home Assistant).

- Core **esp32 di Espressif 2.0.17**, scheda **ESP32S3 Dev Module**
- USB CDC On Boot: *Enabled*; Flash 16 MB; partizioni *16M Flash (3MB APP/9.9MB FATFS)*; PSRAM *OPI PSRAM*; upload 921600
- Librerie: WiFiManager (tzapu), ArduinoJson, più quelle incluse nel core (BLE, FFat, ESPmDNS…)
- Con una scheda con meno flash/PSRAM adatta partizioni e opzioni PSRAM.

## Protocollo del pannello

Il pannello espone il servizio `0000fa02-…` (scrittura) e la notifica `0000fa03-…`. Dopo il handshake `08 00 01 80 HH MM SS 00` (con l'ora attuale) / `04 00 05 80`, ogni fotogramma è un PNG 32×32 (header di 15 byte con CRC) inviato a blocchi; il firmware lo rimanda ogni 3 s perché altrimenti il pannello torna alla sua animazione. Per l'orologio del pannello il comando è `0B 00 06 01 <stile> 01 01 <anno> <mese> <giorno> <giorno della settimana> 00`, dato dopo l'ora del handshake.

## ☕ Offrimi un caffè

Per l'uso non commerciale il progetto è gratuito. Se ti piace e vuoi sostenerlo, puoi offrirmi un caffè con PayPal (postamiaok@gmail.com): [☕ Offrimi un caffè](https://www.paypal.com/donate/?business=postamiaok%40gmail.com&no_recurring=0&item_name=Offrimi+un+caff%C3%A8+-+B.K.+Light+Clock&currency_code=EUR). È una donazione libera e volontaria, non cambia la licenza.

## Licenza

Gratis per uso personale, hobby, studio e altri usi non commerciali ([PolyForm Noncommercial 1.0.0](LICENSE)). Se vuoi inserirlo in un prodotto che vendi serve una licenza commerciale: **1,00 USD per ogni prodotto venduto**, vedi [COMMERCIAL.md](COMMERCIAL.md). Contatto: bancolab70@gmail.com. Avvisi di terze parti in [NOTICE.md](NOTICE.md).

## Crediti

Meteo: [Open-Meteo.com](https://open-meteo.com/). Ispirato a WifiTetrisClock di Brian Lough.
