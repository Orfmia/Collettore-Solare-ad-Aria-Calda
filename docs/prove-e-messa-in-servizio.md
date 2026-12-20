# Prove e messa in servizio

## 1. Prove al banco (scheda sola, modalità `BANCO_PROVA`)

Attiva `#define BANCO_PROVA`, carica via USB e apri il monitor seriale a 115200 baud. Controlla che l'indirizzo `IP_SCHEDA_PROVA` sia libero.

| # | Prova | Risultato atteso |
|---|---|---|
| 1 | Avvio | Sul monitor: IP corretto, `Connesso al server MQTT`, `Servomotore 0 OK!`, `Servomotore 1 OK!` |
| 2 | MQTT | Compaiono i topic `Casa/CollettoreAriaCaldaTest/…` e `Stato = online` |
| 3 | Allarmi senza sonde | Dopo circa 30 s: `Allarme = SONDA_PANNELLO,SONDA_CASA` |
| 4 | Emergenza | Di giorno (8-17) il livello sale da 1 a 3, un passo ogni 10 s. Di notte resta a 0 |
| 5 | Offline | Stacca l'USB: entro circa 1 minuto e mezzo `Stato = offline` |
| 6 | OTA | Dopo il riavvio, carica di nuovo via rete con la tua password OTA |

Con sonda, relè e servo collegati:

| # | Prova | Risultato atteso |
|---|---|---|
| 7 | Sonde | Temperature corrette su seriale e MQTT; `Allarme = OK` |
| 8 | Automatico | Scalda la sonda del pannello con la mano: sopra 27 °C livello 1, 32 °C livello 2, 37 °C livello 3, 42 °C livello 4, 47 °C livello 5 |
| 9 | Relè | Livello 1 = relè A, 2 = B, 3 = C, 4 = D, 5 = nessun relè ma HS acceso; 0 = tutto spento |
| 10 | Servo | Alimentali da un 5 V esterno (non dall'USB) con GND in comune. All'avvio si chiudono uno alla volta; poi si aprono e chiudono lentamente fino a fine corsa, senza ronzii |

## 2. Installazione definitiva

1. **Rimetti le due barre** davanti a `BANCO_PROVA` (altrimenti la scheda usa IP e topic di test).
2. Ricompila e carica via USB.
3. Togli alimentazione a tutto il sistema.
4. Installa la scheda e ridai alimentazione.

## 3. Collaudo in campo

| # | Prova | Risultato atteso |
|---|---|---|
| 1 | Avvio | MQTT connesso, servo OK, valvole chiuse una alla volta |
| 2 | Home Assistant | I sensori si aggiornano; `Allarme = OK`, `Stato = online` |
| 3 | Manuale: valvole | `Manuale = 1`, poi `ValvolaAperta = 1`: le valvole si aprono lentamente fino a fine corsa, senza vibrazioni a 0° e 180° |
| 4 | Manuale: velocità | Con valvola aperta invia a `VelocitaVentola` 28, 33, 38, 43, 48: la ventola sale dal livello 1 al 5, uno alla volta, senza scatti alla velocità massima |
| 5 | Manuale: chiusura | `ValvolaAperta = 0`: la ventola si ferma subito, dopo 5 s le valvole si chiudono |
| 6 | Ritorno in automatico | `Manuale = 0`: il sistema riprende a regolare |
| 7 | Automatico | In una giornata di sole la ventola segue le soglie |
| 8 | Sonda pannello | Scollegala: dopo circa 30 s `Allarme = SONDA_PANNELLO`; di giorno ventola al livello 3 con valvole aperte. Ricollegala: torna `OK` |
| 9 | Broker spento | Ferma il broker: la regolazione continua. Riaccendilo: la scheda si riconnette entro circa 10 s |
| 10 | Offline | Togli alimentazione all'ESP32: entro circa 1 minuto e mezzo `Stato = offline` |
| 11 | OTA | Carica di nuovo il firmware via rete |

**In estate:** con il telo e l'aria calda la sonda del pannello supera facilmente i 27 °C. Finite le prove, togli alimentazione.
