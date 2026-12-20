---
title: "Collettore solare ad aria calda – Firmware 118"
subtitle: "Installazione, prove e ritorno alla versione 115"
date: "Novembre 2026"
lang: it
---

# 1. Contenuto del pacchetto

| File | A cosa serve |
|--------------|--------------------|
| `VentolaSolareP_118/VentolaSolareP_118.ino` | Il nuovo firmware, per core ESP32 **3.3.12**. La cartella ha lo stesso nome del file, come vuole l'IDE Arduino. |
| `ISTRUZIONI.pdf` / `ISTRUZIONI.md` | Questo documento (stesso contenuto, due formati). |
| `home_assistant_esempio.yaml` | Esempio di automazioni Home Assistant per le notifiche di allarme e di scheda offline. |

**Cronologia delle versioni**

| Versione | Cosa contiene |
|----|------------------------------|
| 115 | Versione originale in esercizio da 4 anni (core ESP32 2.x, libreria ServoESP32). |
| 116 | Versione intermedia di revisione: **non usarla**. |
| 117 | Correzioni, sicurezza e passaggio al core 3.3.12. **Compilata con successo** il 21/11/2026 (994.368 byte, 75% della memoria programma). |
| 118 | **La 117 più l'interruttore `BANCO_PROVA`**, nessun'altra differenza. Con l'interruttore spento si comporta esattamente come la 117. È la versione di questo pacchetto. |

**Strategia consigliata:** il nuovo firmware va su un **secondo ESP32 DOIT DevKit V1**. La scheda attuale con la 115 resta intatta e pronta: se qualcosa non va, basta rimetterla al suo posto.

# 2. Cosa cambia rispetto alla 115

**Uguale alla 115**

- Soglie, isteresi e salita/discesa di un livello per volta (verificato: risultati identici per ogni livello e temperatura).
- Ciclo automatico ogni 10 secondi, relè per ogni livello, apertura e chiusura lenta delle valvole.
- Modalità manuale con la stessa logica di `VelocitaVentola`.
- Nomi dei topic MQTT e formato dei valori: Home Assistant non va riconfigurato.
- Password OTA: **CollettoreSolareAriaCalda**. Il vecchio commento nel codice diceva "ventolapwm", ma era sbagliato.

**Correzioni e sicurezza**

1. **Senza broker o WiFi la regolazione continua.** Prima il micro si bloccava con ventola e valvole ferme, con rischio di stagnazione oltre 90 °C e di fusione delle valvole in PETG.
2. **Sonda pannello guasta:** allarme MQTT e modalità di emergenza. Dalle 8 alle 17 apre le valvole e porta la ventola al livello 3; di notte tiene tutto spento.
3. **Nuovi topic:**
   - `…/Allarme` può valere `OK`, `SONDA_PANNELLO`, `SONDA_CASA` o `SOVRATEMPERATURA` (oltre 70 °C);
   - `…/Stato` vale `online` o `offline`. Se la scheda sparisce, è il broker a pubblicare `offline`.
4. **Watchdog:** se il programma si blocca per più di 60 secondi, l'ESP32 si riavvia da solo.
5. **Manuale, chiusura valvole:** prima spegne davvero la ventola, poi attende 5 secondi e solo dopo chiude.
6. **Accensione della ventola:** prima seleziona il relè e poi dà alimentazione. Sparisce il colpo di 200 ms alla velocità massima.
7. **Potenza (Watt):** calcolata una sola volta, con ΔT decimale; vale 0 W se una sonda è guasta.
8. **Sonde:** una lettura fallita isolata non abbassa più la ventola. 85,0 °C viene accettato solo se confermato da una seconda lettura.
9. **All'avvio:**
   - pubblica `VelocitaVentola = 0` (prima "100.00", che il micro rileggeva da solo);
   - chiude i servo uno alla volta, per non sovraccaricare l'alimentatore da 0,6 A.
10. **Password MQTT:** non viene più stampata sulla seriale.
11. **Core ESP32 3.3.12:**
    - la libreria ServoESP32 non serve più: è sostituita da una classe interna allo sketch, con gli stessi impulsi (544–2400 µs, 50 Hz);
    - watchdog e OTA aggiornati alla nuova versione del core.
12. **Interruttore `BANCO_PROVA`:** serve per provare il firmware su un secondo ESP32 senza disturbare quello in esercizio (vedi capitolo 5).

**Differenza di comportamento da conoscere:** in automatico, quando si scende a livello 0, la 118 **prima ferma la ventola e poi chiude le valvole**. La 115 faceva il contrario: chiudeva le valvole (circa 1,8 s) con la ventola ancora al livello 1. Se preferisci l'ordine originale, si cambia con due righe in `CicloAutomatico()`.

# 3. Preparare l'IDE Arduino per la 118

L'IDE di riferimento è Arduino **1.8.19 su Linux**, quello che usi già.

> **Suggerimento:** se vuoi poter compilare sia la 115 sia la 118 senza cambiare ogni volta core e librerie, usa due copie separate dell'IDE (capitolo 10.2). È il metodo più comodo.

## 3.1 Core ESP32

1. Apri *File → Impostazioni*. In "URL aggiuntive per il Gestore schede" deve esserci:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. Apri *Strumenti → Scheda → Gestore schede* e cerca **esp32** (di Espressif Systems).
3. Seleziona la versione **3.3.12** e premi *Installa*. Se è già installata, non fare nulla.

## 3.2 Librerie

Apri *Sketch → #include libreria → Gestione librerie*. Per ogni libreria cerca il nome, scegli la versione indicata dal menu a tendina e premi *Installa* (o *Aggiorna*):

| Libreria | Autore | Versione | Note |
|----------|----------|------|------------------------|
| **OneWire** | Paul Stoffregen | **2.3.8** | **Obbligatoria.** La 2.3.7 non compila con il core 3.x (errore `'GPIO' was not declared`). |
| DallasTemperature | Miles Burton | 3.9.0 | Quella che hai già. |
| PubSubClient | Nick O'Leary | 2.8 | Quella che hai già. |
| ServoESP32 | RoboticsBrno | — | La 118 non la usa. Puoi lasciarla installata: serve alla 115. |

**Se con OneWire 2.3.8 compare ancora `'GPIO' was not declared in this scope`:** alcune copie della 2.3.8 contengono ancora un file della 2.3.7. Rimedio:

1. Apri `https://github.com/PaulStoffregen/OneWire` e scarica il progetto: *Code → Download ZIP*.
2. Dallo ZIP prendi il file `util/OneWire_direct_gpio.h`.
3. Copialo sopra quello in `~/Arduino/libraries/OneWire/util/`.
4. Ricompila.

## 3.3 Impostazioni della scheda

Nel menu *Strumenti*:

- Scheda: **DOIT ESP32 DEVKIT V1**
- Flash Frequency: 80 MHz
- Upload Speed: 921600 (se il caricamento fallisce, prova 115200)
- Core Debug Level: None
- Erase All Flash Before Sketch Upload: **Enabled** solo al primo caricamento sulla scheda nuova, poi Disabled

## 3.4 Prima compilazione

1. Copia la cartella `VentolaSolareP_118` nella cartella dei tuoi sketch.
2. Apri `VentolaSolareP_118.ino`.
3. Premi *Verifica* (✓). Deve finire con "Compilazione terminata" e la dimensione del programma: circa **994.000 byte (75%)**.

Durante la compilazione OneWire 2.3.8 mostra alcuni **avvisi** ("warning"): `extra tokens at end of #undef directive` e `comparison of unsigned expression in '>= 0' is always true`. Sono innocui, dentro la libreria, e non impediscono la compilazione. Contano solo gli **errori** ("error").

Se compaiono errori, salva il log (*File → Impostazioni → Mostra output dettagliato durante la compilazione*) e conservalo per l'analisi.

# 4. Preparare il nuovo ESP32

1. Usa lo stesso modello: **DOIT ESP32 DevKit V1** (ESP-WROOM-32, 30 pin).
2. Etichetta le due schede, per esempio "**115 – originale**" e "**118 – nuova**".
3. *(Facoltativo, ma consigliato)* Fai un backup completo della scheda 115. Collegala via USB e, in un terminale, esegui:

   ```
   ~/.arduino15/packages/esp32/tools/esptool_py/5.3.1/esptool --chip esp32 --port /dev/ttyUSB0 read-flash 0 0x400000 backup_115.bin
   ```

   La porta (`/dev/ttyUSB0`) è quella che vedi in *Strumenti → Porta*. Conserva `backup_115.bin` insieme a questo pacchetto.

# 5. Prove al banco (scheda nuova, modalità BANCO_PROVA)

In questa modalità la scheda nuova usa **IP 192.168.1.156**, nome **CollettoreSolareAriaCaldaTest** e topic che iniziano con **`CasaMian/CollettoreAriaCaldaTest/`**. Così puoi provarla anche con la 115 accesa, senza conflitti.

> Controlla prima che l'indirizzo **192.168.1.156** sia libero nella tua rete. Se è occupato, cambia `IP_ULTIMO_NUMERO 156` nello sketch.

## 5.1 Caricamento

1. Nello sketch trova la riga `//#define BANCO_PROVA`.
2. Togli le due barre, così: `#define BANCO_PROVA`.
3. Collega la scheda nuova via USB e premi *Carica* (→).
4. Apri il *Monitor seriale* a **115200 baud**.

## 5.2 Cosa controllare

Con la sola scheda, senza sonde, relè e servo:

| # | Prova | Risultato atteso |
|---|-----------|-----------------------------------|
| 1 | Avvio | Sul monitor: `Connesso con IP=192.168.1.156`, `Connesso al server MQTT`, `Servomotore 0 OK!`, `Servomotore 1 OK!` |
| 2 | MQTT | Con MQTT Explorer o da Home Assistant: compaiono i topic `CasaMian/CollettoreAriaCaldaTest/…` e `Stato = online` |
| 3 | Allarmi senza sonde | Dopo circa 30 s: `Allarme = SONDA_PANNELLO,SONDA_CASA` |
| 4 | Emergenza | Di giorno (8–17) il livello sale da 1 a 3, un passo ogni 10 s (`Duty` = 1, 2, 3). Di notte resta a 0. |
| 5 | Offline | Stacca l'USB: entro circa 1 minuto e mezzo `Stato = offline` |
| 6 | OTA | Ricollega, aspetta l'avvio, poi carica di nuovo via rete. Porta: *CollettoreSolareAriaCaldaTest*; password: **CollettoreSolareAriaCalda** |

Se hai a disposizione una sonda DS18B20, i relè e i servo, fai anche queste prove:

| # | Prova | Risultato atteso |
|---|-----------|-----------------------------------|
| 7 | Sonde collegate | Temperature corrette su seriale e MQTT; `Allarme = OK` |
| 8 | Automatico | Scalda la sonda pannello con la mano o un phon (senza esagerare): sopra 27 °C livello 1, 32 °C livello 2, 37 °C livello 3, 42 °C livello 4, 47 °C livello 5 |
| 9 | Relè | Livello 1 = relè A eccitato, 2 = B, 3 = C, 4 = D, 5 = nessun relè ma HS acceso; 0 = tutto spento |
| 10 | Servo | Alimentali da un 5 V esterno (non dall'USB), con GND in comune. All'avvio si chiudono uno alla volta; poi si aprono e chiudono lentamente fino a fine corsa, senza ronzii |

# 6. Installazione definitiva

1. **Rimetti le due barre:** `//#define BANCO_PROVA`. È fondamentale: altrimenti la scheda userebbe IP e topic di test.
2. Ricompila e carica via **USB** sulla scheda nuova.
3. **Togli alimentazione** a tutto il sistema (spina o magnetotermico).
4. Togli la scheda 115 e mettila da parte, con l'etichetta, in un sacchetto antistatico.
5. Inserisci la scheda 118 negli stessi connettori.
6. Ridai alimentazione.

# 7. Test completo in campo

Tieni il portatile collegato via USB con il monitor seriale aperto, oppure segui i valori da Home Assistant.

| # | Prova | Risultato atteso |
|---|-----------|-----------------------------------|
| 1 | Avvio | IP `.155`, MQTT connesso, servo OK, valvole chiuse una alla volta |
| 2 | Home Assistant | I sensori di sempre si aggiornano; in più `Allarme = OK` e `Stato = online` |
| 3 | Manuale: valvole | Metti Manuale = 1, poi ValvolaAperta = 1: le valvole si aprono lentamente **fino a fine corsa come prima**, senza vibrazioni a 0° e 180°. **È il punto più importante da verificare.** |
| 4 | Manuale: velocità | Con la valvola aperta invia a `VelocitaVentola` 28, poi 33, 38, 43, 48: la ventola sale dal livello 1 al 5 (un livello per volta). All'accensione nessuno scatto alla velocità massima. |
| 5 | Manuale: chiusura | ValvolaAperta = 0: la ventola si ferma subito, dopo 5 s le valvole si chiudono |
| 6 | Ritorno in automatico | Manuale = 0: il sistema riprende a regolare da solo |
| 7 | Automatico | In una giornata di sole (o togliendo in parte il telo estivo) la ventola segue le soglie come prima |
| 8 | Sonda pannello | Scollega la sonda pannello: dopo circa 30 s `Allarme = SONDA_PANNELLO`; di giorno ventola al livello 3 con valvole aperte. Ricollegala: torna `OK` e la regolazione normale. |
| 9 | Broker spento | Ferma il broker MQTT (o il Raspberry): la regolazione deve continuare. Riaccendilo: il micro si riconnette entro circa 10 s. |
| 10 | Offline | Togli alimentazione all'ESP32: entro circa 1 minuto e mezzo `Stato = offline` |
| 11 | OTA | Carica di nuovo la 118 via rete con la password **CollettoreSolareAriaCalda** |

**In estate:** con il telo e l'aria calda la sonda pannello supera facilmente i 27 °C. Finite le prove, ricordati di **togliere alimentazione** come fai sempre in estate.

# 8. Home Assistant: notifiche (da fare)

Senza queste due notifiche, allarmi e scheda offline restano invisibili. Il file `home_assistant_esempio.yaml` contiene le due automazioni:

- **Allarme collettore:** scatta quando `CasaMian/CollettoreAriaCalda/Allarme` è diverso da `OK`;
- **Collettore offline:** scatta quando `CasaMian/CollettoreAriaCalda/Stato` diventa `offline`.

In entrambe sostituisci `notify.notify` con il servizio di notifica del tuo telefono, per esempio `notify.mobile_app_nometelefono`.

# 9. Aggiornamenti successivi via OTA

- Il **primo** caricamento della 118 si fa **via USB**: dal core 3.3.1 cambia il protocollo di autenticazione OTA, e via USB si aggiornano anche bootloader e partizioni.
- Dal secondo caricamento in poi l'OTA funziona come prima: *Strumenti → Porta → CollettoreSolareAriaCalda*, password **CollettoreSolareAriaCalda**.

# 10. Tornare alla versione 115

## 10.1 Il modo più semplice: rimettere la scheda vecchia

1. Togli alimentazione.
2. Sostituisci la scheda 118 con la scheda "**115 – originale**".
3. Ridai alimentazione.

Non serve l'IDE. Se la scheda 115 si fosse guastata, puoi scrivere su una scheda qualsiasi il backup del capitolo 4:

```
esptool --chip esp32 --port /dev/ttyUSB0 write-flash 0 backup_115.bin
```

## 10.2 Consigliato: due IDE separati (115 e 118)

L'IDE Arduino 1.8.19 ha una modalità "portable": ogni copia tiene core e librerie nella propria cartella. Così non devi mai cambiare versioni avanti e indietro.

1. Scarica di nuovo Arduino IDE **1.8.19 per Linux** da arduino.cc (sezione *Legacy IDE 1.8.x*).
2. Estrailo in una cartella diversa, per esempio `~/arduino-1.8.19-115`.
3. Dentro quella cartella crea una sottocartella vuota chiamata **`portable`**.
4. Avvia quella copia con `~/arduino-1.8.19-115/arduino`. Avrà core e librerie tutti suoi, separati dall'altra copia.
5. In questa copia installa la configurazione della 115 (capitolo 10.3).

Da quel momento: `~/arduino-1.8.19/arduino` serve per la **118**, `~/arduino-1.8.19-115/arduino` per la **115**.

## 10.3 Configurazione dell'IDE per compilare la 115

Se usi un solo IDE, questi passi sostituiscono la configurazione della 118 (poi dovrai rifare il capitolo 3).

1. **Core ESP32 2.x.** In *Gestore schede → esp32* scegli una versione **2.0.x** e installala (sostituisce la 3.3.12).
   - La più recente è la **2.0.17**. Con OneWire 2.3.8 + core 2.0.17 è stato segnalato un caso in cui le sonde non venivano trovate, mentre con le versioni fino alla 2.0.13 funzionava.
   - Se dopo il caricamento le temperature risultano −127, prova la **2.0.13**.
2. **OneWire 2.3.7.** In *Gestione librerie → OneWire* scegli la versione **2.3.7** e premi *Installa*. È la versione con cui la 115 ha sempre funzionato.
3. **ServoESP32 1.0.2.** Deve essere presente: è in `~/Arduino/libraries/ServoESP32`. Se l'avessi tolta, reinstallala da *Gestione librerie* cercando **ServoESP32**, versione 1.0.2.
4. **DallasTemperature 3.9.0 e PubSubClient 2.8:** invariate.
5. Apri `VentolaSolareP_115_OK_nuova_mappatura.ino`, verifica e carica.
6. Controlla che le temperature siano corrette, non −127.

**Riepilogo delle due configurazioni**

| | Firmware 118 | Firmware 115 |
|------------|----------|------------------|
| Core ESP32 (Espressif) | **3.3.12** | **2.0.x** (2.0.17, oppure 2.0.13 se le sonde non vengono lette) |
| OneWire | **2.3.8** | **2.3.7** |
| ServoESP32 | non usata | **1.0.2** |
| DallasTemperature | 3.9.0 | 3.9.0 |
| PubSubClient | 2.8 | 2.8 |
| Password OTA | CollettoreSolareAriaCalda | CollettoreSolareAriaCalda |

Nota: la 118 **non compila** con il core 2.x, perché si ferma con un messaggio esplicito. La 115 **non compila** con il core 3.x, a causa della libreria ServoESP32.

# 11. Promemoria hardware (facoltativi, non richiesti dalla 118)

- **Alimentatore HLK-PM01 (5 V, 0,6 A) al limite:** alimenta ESP32, relè e due servo SG90. Se noti riavvii o letture strane mentre si muovono le valvole, passa a un HLK-5M05 (1 A) o a un HLK-10M05 (2 A), oppure usa un 5 V separato per i servo con GND in comune.
- **220 V:** dallo schema sembra che il relè HS interrompa il **neutro**. In quel caso, anche a ventola spenta, regolatore e motore restano sotto tensione. Prima di qualsiasi intervento stacca la spina o il magnetotermico; meglio ancora, fai interrompere la **fase** (verifica con un cercafase).
- **Sonda pannello con cavo lungo:** se l'allarme `SONDA_PANNELLO` scatta ogni tanto senza motivo, porta la sua resistenza di pull-up da 4,7 kΩ a 2,2 kΩ.
- **Credenziali:** password WiFi e MQTT sono scritte in chiaro nello sketch. Non condividere il file senza oscurarle.
