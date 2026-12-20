# Home Assistant

Il firmware pubblica i dati su MQTT. Con l'integrazione MQTT di Home Assistant si ottengono sensori, comandi manuali, energia prodotta e dashboard.

## Cosa installare

| File | Contenuto |
|---|---|
| [`home-assistant/collettore_package.yaml`](../home-assistant/collettore_package.yaml) | Sensori MQTT, interruttori e numero per la modalità manuale, calcolo dell'energia (integrale della potenza) con contatori giornaliero, mensile e annuale |
| [`home-assistant/dashboard.yaml`](../home-assistant/dashboard.yaml) | Vista Lovelace: temperatura pannello, portata, potenza, energia, grafici, allarmi e comandi |
| [`home-assistant/automazioni.yaml`](../home-assistant/automazioni.yaml) | Notifiche di allarme e di scheda offline |

### Passi

1. Abilita i package in `configuration.yaml`:
   ```yaml
   homeassistant:
     packages: !include_dir_named packages
   ```
2. Copia `collettore_package.yaml` in `<config>/packages/collettore.yaml` e riavvia Home Assistant.
3. Crea una vista nella dashboard, apri l'*editor YAML grezzo* e incolla il contenuto di `dashboard.yaml`.
4. Incolla le automazioni in `automations.yaml`, sostituendo `notify.notify` con il servizio di notifica del tuo telefono (per esempio `notify.mobile_app_nometelefono`). Senza queste notifiche, gli allarmi restano invisibili.

Se cambi `TOPIC_BASE` nel firmware, adatta anche i topic nel package.

## Entità create

| Entità | Contenuto |
|---|---|
| `sensor.collettore_temperatura_pannello` | °C, sonda in alto all'uscita dell'aria |
| `sensor.collettore_temperatura_stanza` | °C, sonda di aspirazione a pavimento |
| `sensor.collettore_potenza` | W, stima del firmware |
| `sensor.collettore_portata_aria` | m³/h del livello attuale |
| `sensor.collettore_livello_ventola` | livello 0-5 |
| `sensor.collettore_allarme` | `OK` o elenco degli allarmi |
| `binary_sensor.collettore_online` | scheda raggiungibile |
| `sensor.collettore_energia_totale`, `..._giornaliera`, `..._mensile`, `..._annuale` | kWh |
| `switch.collettore_manuale`, `switch.collettore_valvola_aperta`, `number.collettore_velocita_ventola` | comandi manuali |

La potenza è una **stima** calcolata con costanti tarate sull'impianto: l'energia che ne deriva non è una misura.

Provare la dashboard senza impianto? Vedi [simulazione.md](simulazione.md).
