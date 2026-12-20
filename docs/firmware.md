# Firmware

Sketch: [`firmware/CollettoreSolare/CollettoreSolare.ino`](../firmware/CollettoreSolare/CollettoreSolare.ino)

## Requisiti

| Elemento | Versione |
|---|---|
| IDE Arduino | 1.8.19 o 2.x |
| Core ESP32 di Espressif | **3.3.12** (o successivo 3.x) |
| OneWire (Paul Stoffregen) | **2.3.8** (la 2.3.7 non compila con il core 3.x) |
| DallasTemperature (Miles Burton) | 3.9.0 |
| PubSubClient (Nick O'Leary) | 2.8 |

La libreria ServoESP32 **non serve**: è sostituita dalla classe `ServoLEDC` inclusa nello sketch. Lo sketch si ferma con un messaggio chiaro se compilato con il core 2.x.

## Preparare l'IDE

1. In *File → Impostazioni* aggiungi alle URL del Gestore schede:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. In *Gestore schede* installa **esp32** di Espressif, versione 3.3.12.
3. In *Gestione librerie* installa le tre librerie sopra, con le versioni indicate.
4. Scheda: **DOIT ESP32 DEVKIT V1**, Flash Frequency 80 MHz, Upload Speed 921600 (115200 se il caricamento fallisce), Core Debug Level None.
   Al primo caricamento su una scheda nuova puoi abilitare *Erase All Flash Before Sketch Upload*, poi disabilitalo.

Se con OneWire 2.3.8 compare ancora l'errore `'GPIO' was not declared in this scope`, alcune copie contengono un file della 2.3.7: scarica il progetto da <https://github.com/PaulStoffregen/OneWire> e copia `util/OneWire_direct_gpio.h` in `Arduino/libraries/OneWire/util/`.

Durante la compilazione OneWire mostra alcuni avvisi (`extra tokens at end of #undef directive`, `comparison of unsigned expression ... is always true`): sono innocui. Contano solo gli errori.

## Configurazione: `secrets.h`

1. Copia `firmware/CollettoreSolare/secrets.h.example` in `firmware/CollettoreSolare/secrets.h`.
2. Inserisci WiFi, broker MQTT, indirizzi di rete e l'hash SHA256 della password OTA:
   ```
   echo -n "la-mia-password-ota" | sha256sum
   ```
3. `secrets.h` è nel `.gitignore`: non finirà su GitHub.

Altre impostazioni nello sketch:

| Costante | Significato |
|---|---|
| `MassimoDutyLivello[]`, `IsteresiLivello[]` | soglie di temperatura e isteresi dei 5 livelli |
| `PortataAriaVelocita[]` | portata in m³/h per livello (solo per i valori pubblicati) |
| `CostanteVelocita_1..5` | W per °C di differenza, per il calcolo della potenza stimata |
| `LIVELLO_EMERGENZA`, `ORA_INIZIO_GIORNO`, `ORA_FINE_GIORNO` | modalità di emergenza con sonda guasta |
| `SOGLIA_ALLARME_SOVRATEMP` | soglia dell'allarme sovratemperatura (70 °C) |
| `WDT_TIMEOUT_S` | timeout del watchdog (60 s) |
| `TZ_INFO` | fuso orario (Italia con ora legale) |
| `TOPIC_BASE` | prefisso dei topic MQTT |

## Topic MQTT

Prefisso predefinito: `Casa/CollettoreAriaCalda/`

**Pubblicati dalla scheda** (ogni 10 s in automatico):

| Topic | Valore |
|---|---|
| `TemperaturaPannello` | °C, due decimali (non pubblicato se la sonda è guasta) |
| `TemperaturaInterna` | °C della stanza (non pubblicato se la sonda è guasta) |
| `Watt` | potenza stimata; 0 con una sonda guasta |
| `Airflow` | portata d'aria in m³/h del livello attuale |
| `Duty` | livello di ventilazione 0-5 |
| `Allarme` (retained) | `OK` oppure elenco di `SONDA_PANNELLO`, `SONDA_CASA`, `SOVRATEMPERATURA` |
| `Stato` (retained) | `online` / `offline` (Last Will) |

**Comandi in ingresso:**

| Topic | Valore | Effetto |
|---|---|---|
| `Manuale` | `1` / `0` | modalità manuale / automatica |
| `ValvolaAperta` | `1` / `0` | solo in manuale: apre le valvole senza accendere la ventola; con `0` spegne la ventola, attende 5 s e chiude |
| `VelocitaVentola` | 0..100 | solo in manuale, con valvola aperta: viene passato alla stessa funzione delle soglie usata in automatico, quindi il livello sale o scende di uno per volta |

All'avvio la scheda si pone in automatico, con valvole chiuse e velocità 0.

In modalità manuale la sicurezza è affidata all'utente (l'allarme di sovratemperatura viene comunque pubblicato).

## Comportamento da conoscere

- Quando in automatico si scende a livello 0, **prima si ferma la ventola e poi si chiudono le valvole**. Se preferisci l'ordine inverso, basta scambiare le due righe corrispondenti in `CicloAutomatico()`.
- Il primo caricamento va fatto **via USB**. Dai successivi si può usare l'OTA (*Strumenti → Porta → la scheda in rete*), con la password scelta.

## Banco di prova (`BANCO_PROVA`)

Togliendo le due barre davanti a `#define BANCO_PROVA` la scheda usa il nome `...Test`, l'IP `IP_SCHEDA_PROVA` e i topic `Casa/CollettoreAriaCaldaTest/`. Puoi così provare il firmware su una seconda scheda mentre quella in esercizio resta accesa. **Prima dell'installazione definitiva rimetti le barre e ricompila.**

## Backup della scheda in esercizio (consigliato prima di aggiornare)

```
esptool --chip esp32 --port /dev/ttyUSB0 read-flash 0 0x400000 backup.bin
```

Per ripristinarlo: `esptool --chip esp32 --port /dev/ttyUSB0 write-flash 0 backup.bin`.
