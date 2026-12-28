# Collettore solare ad aria calda con controllo ESP32

Un collettore solare **ad aria** autocostruito che scalda un'abitazione: l'aria viene aspirata dal basso della stanza, riscaldata dal sole dentro un pannello esterno e rimessa in circolo, calda, nell'ambiente. Un **ESP32** misura le temperature, regola la velocità della ventola (5 livelli) e apre/chiude due valvole a farfalla, così di notte l'aria calda non torna indietro verso il pannello freddo.

![Il pannello installato](docs/img/pannello-installato.jpg)

> **Dati di funzionamento:** dal 16 ottobre 2023 al 20 dicembre 2026 il sistema ha prodotto circa **4430 kWh** di energia termica. La produzione è concentrata nella stagione invernale: da primavera a inizio autunno il pannello è coperto con un telo e il sistema è spento.
> ## Ritorno economico payback
Nei dati rilevati dal **16 ottobre 2023 al 20 dicembre 2026** (1.161 giorni, pari a **3,18 anni**), il collettore ha prodotto circa **4.430 kWh termici** (media di **~1.394 kWh/anno**, concentrati nella stagione invernale). L'assorbimento elettrico di ventola, servomotori ed ESP32 è considerato **nullo** ai fini del bilancio economico, perché il sistema opera con irraggiamento solare in cui l'impianto fotovoltaico domestico copre ampiamente i consumi ausiliari.

Confrontando l'energia termica utile con una caldaia a condensazione (rendimento indicativo del 90%, ~9,0 kWh termici per Smc), la produzione equivale a **~155 Smc/anno** di gas naturale.

- **Costo indicativo del pannello:** 3.500 €
- **Detrazione fiscale (55% in 10 anni):** 1.925 € (192,50 €/anno, subordinata a capienza IRPEF)
- **Costo netto di riferimento:** 1.575 €

| Scenario gas (tutto incluso) | Costo kWh termico | Risparmio annuo stimato | Payback semplice (su 1.575 € netti) | Payback semplice (su 3.500 € lordi) |
| :--- | :---: | :---: | :---: | :---: |
| **1,05 €/Smc** | 0,117 € | ~163 € | **9,7 anni** | 21,5 anni |
| **1,25 €/Smc** | 0,139 € | ~194 € | **8,1 anni** | 18,1 anni |
| **1,50 €/Smc** | 0,167 € | ~232 € | **6,8 anni** | 15,1 anni |
| **1,75 €/Smc** | 0,194 € | ~271 € | **5,8 anni** | 12,9 anni |

*Nota:* il payback semplice qui riportato divide il capitale per il solo risparmio gas annuo (senza attualizzazione e senza cumulare le rate fiscali nel flusso di cassa anno per anno); il risultato effettivo dipende dalla tariffa gas, dal rendimento dell'impianto esistente e dall'effettiva fruizione della detrazione.

> ⚠️ **Sicurezza.** Il progetto comprende parti a **230 V** (regolatore di velocità, ventola, alimentatore). Va costruito solo da chi sa lavorare in sicurezza su impianti elettrici. Leggi [docs/sicurezza.md](docs/sicurezza.md) prima di iniziare. Il progetto è offerto "così com'è", senza alcuna garanzia (vedi licenze).

## Come funziona

![Principio di funzionamento](docs/img/principio-funzionamento.jpeg)

1. La **ventola** fa circolare l'aria: l'aspira dal basso nella stanza, la manda nel pannello, la riprende calda dall'alto e la immette in casa.
2. La **sonda del pannello** (DS18B20, in alto, all'uscita dell'aria calda) decide il livello di ventilazione. Più il pannello è caldo, più la ventola va veloce, con isteresi per evitare continui cambi di velocità.
3. La **sonda della stanza** (a pavimento) serve a stimare la potenza resa (watt) in base alla differenza di temperatura e alla portata d'aria.
4. Due **valvole a farfalla**, una in ingresso e una in uscita, mosse da servomotori SG90, si chiudono quando la ventola è ferma. Si aprono appena serve ventilare.
5. L'ESP32 pubblica i dati via **MQTT** (utile con Home Assistant) e accetta comandi per il funzionamento manuale.

### Livelli di ventilazione

| Livello | Sale quando T pannello ≥ | Scende quando T pannello ≤ | Portata indicativa |
|:--:|:--:|:--:|:--:|
| 0 (spento) | 27 °C | | 0 |
| 1 | 32 °C | 25 °C | 100 m³/h |
| 2 | 37 °C | 28 °C | 120 m³/h |
| 3 | 42 °C | 33 °C | 140 m³/h |
| 4 | 47 °C | 38 °C | 166 m³/h |
| 5 | | 43 °C | 215 m³/h |

Si cambia di un solo livello alla volta, a cicli di 10 secondi. Le soglie sono nel firmware (`MassimoDutyLivello` e `IsteresiLivello`) e vanno adattate al proprio impianto.

### Sicurezze del firmware

- Se **WiFi o broker MQTT** non sono raggiungibili, la regolazione continua comunque.
- Se la **sonda del pannello** si guasta, il sistema passa a una modalità di emergenza: di giorno (8-17) valvole aperte e ventola al livello 3, di notte tutto spento. Viene pubblicato l'allarme `SONDA_PANNELLO`.
- Sopra 70 °C sul pannello viene pubblicato l'allarme `SOVRATEMPERATURA`.
- Il **watchdog** riavvia l'ESP32 se il programma si blocca per più di 60 s.
- Se la scheda sparisce dalla rete, il broker pubblica `offline` (Last Will MQTT).

## Provalo senza impianto

Il [simulatore](docs/simulazione.md) pubblica via MQTT i dati di una giornata (serena, variabile, coperta, sonda guasta…) per vedere la dashboard di Home Assistant in funzione e provare le notifiche.

![Tre giornate simulate](docs/img/simulazione-giornata.png)

## Contenuto del repository

| Percorso | Contenuto |
|---|---|
| [`firmware/CollettoreSolare/`](firmware/CollettoreSolare/) | Sketch Arduino per ESP32 e file `secrets.h.example` |
| [`docs/costruzione.md`](docs/costruzione.md) | Costruzione del pannello, delle valvole e scelta della ventola |
| [`docs/collegamenti.md`](docs/collegamenti.md) | Elenco dei pin, schema dei collegamenti, parte a 230 V |
| [`docs/firmware.md`](docs/firmware.md) | Installazione dell'IDE, configurazione, topic MQTT, modalità manuale |
| [`docs/prove-e-messa-in-servizio.md`](docs/prove-e-messa-in-servizio.md) | Prove al banco e collaudo in campo |
| [`docs/home-assistant.md`](docs/home-assistant.md) | Installazione di package, dashboard e notifiche in Home Assistant |
| [`docs/sicurezza.md`](docs/sicurezza.md) | Avvertenze elettriche e di sicurezza |
| [`home-assistant/`](home-assistant/) | Package (sensori, comandi, energia), dashboard e automazioni per allarme e scheda offline |
| [`docs/simulazione.md`](docs/simulazione.md) | Simulatore di dati MQTT per provare la dashboard senza impianto |
| [`tools/simulatore_mqtt.py`](tools/simulatore_mqtt.py) | Lo script del simulatore |

## Elenco dei componenti

| Componente | Note |
|---|---|
| ESP32 DOIT DevKit V1 (30 pin) | microcontrollore |
| 2 × sonda DS18B20 | pannello e stanza, con resistenza di pull-up da 4,7 kΩ ciascuna e condensatore da 68 nF tra DATA e GND |
| Modulo a relè (almeno 5 canali, attivi bassi) | quattro per il selettore di velocità, uno per l'alimentazione della ventola |
| Regolatore di velocità a 5 velocità | nel prototipo un Vortice SCRR5L |
| Ventola centrifuga 230 V | nel prototipo una turbina da 150 mm, 600 m³/h nominali, 100 W |
| 2 × servomotore SG90 | uno per valvola |
| 2 × valvola a farfalla per condotto | il prototipo usa dischi con asse mosso da un servo |
| Alimentatore 5 V | nel prototipo HLK-PM01 (0,6 A): al limite, meglio 1 A o più |
| Pannello ad aria | vedi [costruzione](docs/costruzione.md) |

## Stato del progetto

Il sistema è in funzione dall'autunno 2023. Il firmware descritto qui (v1.0) è la versione riveduta con connessioni non bloccanti, watchdog, allarmi e passaggio al core ESP32 3.x. Le segnalazioni e i miglioramenti sono benvenuti tramite *issue* e *pull request*.

## Licenza

- **Codice** (cartella `firmware/` e automazioni): [GPL-3.0-or-later](LICENSE).
- **Documentazione, disegni e foto** (`docs/`, `README.md`): [CC BY-SA 4.0](LICENSE-DOCS.md).
