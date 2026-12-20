# Simulazione dei dati

Lo script [`tools/simulatore_mqtt.py`](../tools/simulatore_mqtt.py) pubblica sul broker MQTT gli stessi topic del firmware, con i dati di una giornata simulata. Serve a:

- provare la dashboard di Home Assistant (e le notifiche di allarme) **senza hardware**, o in una giornata di pioggia;
- vedere come si comportano soglie e isteresi nelle diverse condizioni;
- provare il package prima di installare la scheda.

![Esempio: tre giornate simulate](img/simulazione-giornata.png)

## Cosa viene simulato

La **logica di regolazione è la stessa del firmware**: soglie con isteresi, un livello alla volta ogni 10 s, potenza = (T pannello − T stanza) × costante del livello, allarmi e modalità di emergenza. Il **modello termico** (sole, pannello, stanza) è invece semplificato e serve solo a produrre curve plausibili per una giornata di dicembre. Non è una previsione delle prestazioni reali.

| Scenario | Descrizione |
|---|---|
| `sereno` | giornata di sole: il pannello supera i 55-60 °C, ventola al livello 5 nelle ore centrali, circa 12 kWh |
| `variabile` | passaggio di nuvole: la ventola sale e scende spesso |
| `nuvoloso` | giornata coperta: pannello sotto i 15 °C, ventola ferma, produzione nulla |
| `guasto_sonda` | dalle 9 la sonda del pannello smette di rispondere: allarme `SONDA_PANNELLO` e livello 3 fino alle 17 |
| `sovratemperatura` | pannello oltre 70 °C: allarme `SOVRATEMPERATURA` |

## Uso

```bash
pip install paho-mqtt

# giornata serena, un giorno simulato in circa 24 minuti
python3 tools/simulatore_mqtt.py --broker 192.168.1.30 --utente UTENTE --password PASSWORD \
        --prefisso Casa/CollettoreAriaCalda/

# senza broker: scrive i dati su schermo (e su un file CSV)
python3 tools/simulatore_mqtt.py --stampa --scenario sereno --giorni 1 --csv giornata.csv
```

Opzioni utili: `--scenario`, `--accelerazione` (secondi simulati per secondo reale; 1 = tempo reale), `--ora-inizio`, `--giorni`, `--seme` (ripete la stessa giornata).

### Attenzione al prefisso dei topic

Per non sporcare i dati reali, il simulatore usa per impostazione predefinita il prefisso di prova `Casa/CollettoreAriaCaldaTest/`. Per vedere i dati nella dashboard (che usa `Casa/CollettoreAriaCalda/`) hai due strade:

- cambiare i topic nel package in `Casa/CollettoreAriaCaldaTest/` (consigliato: la dashboard reale resta intatta);
- oppure passare `--prefisso Casa/CollettoreAriaCalda/`. **Non farlo mentre l'impianto reale è collegato:** i due flussi di dati si mescolerebbero.

### Limiti con l'accelerazione

- I grafici di Home Assistant mostrano il tempo reale: con `--accelerazione 60` l'intera giornata compare in circa 24 minuti.
- Le energie (`collettore_energia_*`) sono calcolate da Home Assistant sul tempo reale, quindi con l'accelerazione risultano molto più basse. Per vedere valori coerenti usa `--accelerazione 1`.
- Alla chiusura il simulatore pubblica `Stato = offline`.
