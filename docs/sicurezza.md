# Sicurezza

Questo progetto usa la tensione di rete (230 V) e produce aria molto calda. Leggi tutto prima di costruire.

## Elettricità

- Le parti a 230 V sono: ingresso dell'alimentatore 5 V, regolatore di velocità, contatti dei relè e ventola. **Lavora sempre con la spina staccata o il magnetotermico aperto**, e verifica l'assenza di tensione.
- Il relè "HS" (alimentazione generale della ventola) deve interrompere la **fase**, non il neutro. Se interrompe il neutro, anche a ventola ferma il regolatore e il motore restano in tensione. Verifica con un cercafase.
- Usa un contenitore chiuso e isolato per i relè e l'alimentatore, con pressacavi, e collega il conduttore di terra della ventola.
- Usa relè e cavi adatti alla corrente del motore. Il modulo a relè deve avere i contatti a 230 V separati dai circuiti a 5 V.
- Alimentatore: un HLK-PM01 (5 V, 0,6 A) alimenta ESP32, relè e due servo SG90 ed è al limite durante il movimento delle valvole. Se noti riavvii o letture strane, usa un alimentatore da 1 A o più, oppure alimenta i servo con un 5 V separato con GND in comune.
- Se il progetto è collegato a un impianto domestico, fai verificare il lavoro da un elettricista abilitato e rispetta le norme del tuo Paese.

## Calore e materiali

- Senza ventilazione l'aria nel pannello può superare 90 °C (stagnazione). Le parti in plastica poco resistenti al calore (es. PETG) possono deformarsi: scegli materiali adatti per le valvole e i condotti vicini al pannello.
- Per questo il firmware non si ferma se manca la rete e ha una modalità di emergenza. Non basta però: prevedi una soluzione che funzioni anche con l'elettronica spenta (ad esempio valvole che restano nella posizione sicura o aperture di sfogo).
- In estate, con il pannello coperto e il sistema scollegato, controlla che il telo non crei zone di accumulo di calore.

## Elettronica e rete

- Non pubblicare mai `secrets.h` (WiFi, password MQTT, password OTA). Il file è già nel `.gitignore`.
- Cambia le password predefinite del broker MQTT e usa una password OTA non banale.
- Le sonde con cavo lungo possono dare errori di lettura: se `SONDA_PANNELLO` scatta senza motivo, prova a portare il pull-up da 4,7 kΩ a 2,2 kΩ.

## Responsabilità

Il progetto è offerto senza garanzie (vedi `LICENSE`). Chi lo costruisce o lo modifica è l'unico responsabile della propria installazione.
