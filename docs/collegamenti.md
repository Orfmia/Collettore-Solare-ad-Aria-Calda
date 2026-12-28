# Collegamenti elettrici


![Schema dei collegamenti](img/sk11.jpeg)


![Schema dei collegamenti](img/schema-collegamenti.svg)


![Schema dei collegamenti](img/sk1.png)

> ⚠️ La parte a 230 V va realizzata solo da personale competente. Leggi [sicurezza.md](sicurezza.md).

## Pin dell'ESP32 (DOIT DevKit V1)

| Funzione | GPIO | Note |
|---|:--:|---|
| Relè "HS": alimentazione generale ventola | 17 | HIGH = ventola alimentata |
| Relè A: velocità 1 | 5 | attivo basso (LOW = eccitato) |
| Relè B: velocità 2 | 18 | attivo basso |
| Relè C: velocità 3 | 19 | attivo basso |
| Relè D: velocità 4 | 21 | attivo basso; tutti a riposo = velocità 5 |
| Servo valvola 1 | 22 | segnale PWM 50 Hz |
| Servo valvola 2 | 23 | segnale PWM 50 Hz |
| Sonda DS18B20 pannello | 16 | 1-Wire con pull-up 4,7 kΩ |
| Sonda DS18B20 stanza | 4 | 1-Wire con pull-up 4,7 kΩ |
| LED della scheda | 2 | acceso durante le operazioni |
| Scorta | 32, 33 | liberi |

## Parte a bassa tensione

- **Alimentatore 5 V** (nel prototipo HLK-PM01): alimenta ESP32 (pin VIN), modulo relè e servo.
- **Servo:** alimentazione da 5 V con GND in comune con l'ESP32. Un condensatore elettrolitico sull'alimentazione dei servo aiuta, ma non è presente nel prototipo.
- **Sonde DS18B20:** alimentate a 3,3 V. Ogni sonda ha il pull-up da 4,7 kΩ tra DATA e 3,3 V. Il prototipo ha anche un condensatore da 68 nF tra DATA e GND.
- Con cavi lunghi verso il pannello, il pull-up può essere abbassato a 2,2 kΩ se si hanno errori di lettura.

## Parte a 230 V

Il regolatore a 5 velocità ha un selettore rotativo che collega la linea a una delle prese dell'autotrasformatore. Nel prototipo quattro contatti dei relè, collegati in cascata, replicano il selettore:

- relè A eccitato → velocità 1; B → velocità 2; C → velocità 3; D → velocità 4;
- nessun relè eccitato → velocità 5;
- il relè "HS" interrompe l'alimentazione generale della ventola.

Gli schemi dell'autotrasformatore variano da modello a modello: **verifica il manuale del tuo regolatore** e non copiare il cablaggio senza controllarlo. Ricorda che "HS" deve interrompere la **fase**.
