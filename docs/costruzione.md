# Costruzione

Questa pagina descrive il prototipo. I materiali e le misure vanno adattati alla propria facciata e alla località.

## Il pannello ad aria

![Dimensioni e percorso dell'aria](img/dimensioni-pannello.svg)

- **Dimensioni:** circa 385 × 262 cm, montato sulla facciata.
- **Vetrazione:** lastra di policarbonato alveolare, con cornice in alluminio.
- **Aria:** entra in basso a destra (aspirata dalla stanza) e percorre il pannello a serpentina fino al foro di uscita in alto a sinistra, dove si trova la sonda del pannello.
- **Passaggi:** i setti interni obbligano l'aria a un percorso lungo, così scambia più calore con l'assorbitore.
- **Sonda pannello:** montata nel punto più alto, all'uscita verso la casa, perché lì l'aria è più calda.

![Il pannello durante il montaggio](img/pannello-vetrazione.jpg)

### Stagionalità

Il pannello serve nel periodo freddo, quando il sole basso entra bene nel collettore. D'estate (circa da fine marzo a fine settembre) il sole alto e la sporgenza della gronda lasciano il pannello in parte in ombra e le temperature salirebbero inutilmente. Per questo:

- si copre il pannello con un telo;
- si **toglie alimentazione** al sistema.

Si riattiva in autunno, all'inizio della stagione di riscaldamento. Le date esatte dipendono dall'orientamento della facciata, dalla latitudine e dalla sporgenza della gronda: verificale sulla tua installazione.

## Valvole a farfalla

![Valvola a farfalla nel condotto](img/valvola-a-farfalla.jpg)

- **Due valvole**: una sul condotto di ingresso (ripresa dalla stanza) e una sul condotto di uscita (mandata in casa).
- Sono dischi che ruotano su un asse all'interno del tubo e lo chiudono. Ognuno è comandato da un servo SG90, con corsa 0°-180°.
- Chiuse, impediscono la circolazione naturale inversa quando la ventola è ferma (di notte l'aria calda non va verso il pannello freddo).
- Il firmware le apre e le chiude lentamente (circa 1,8 s) per limitare il picco di corrente sull'alimentatore.
- Il materiale deve reggere la temperatura dell'aria del pannello.

## Ventola e regolatore di velocità

![Regolatore di velocità a 5 posizioni](img/regolatore-velocita.jpg)

- **Ventola:** centrifuga a turbina, 150 mm, 230 V, circa 100 W e 600 m³/h nominali. Con i condotti e le perdite del pannello la portata reale è molto inferiore (nel firmware 100-215 m³/h, valori indicativi da verificare sul proprio impianto).
- **Regolatore:** a 5 velocità con selettore rotativo (nel prototipo Vortice SCRR5L). Il firmware non sostituisce il selettore: **lo comanda con i relè**, che collegano i contatti corrispondenti alle varie velocità. Con tutti i relè a riposo il regolatore è sulla velocità massima (livello 5).
- Il relè "HS" dà o toglie l'alimentazione generale. Per questo, all'avvio della ventola, il firmware prima seleziona la velocità e poi chiude "HS": non c'è mai un colpo alla velocità massima.

## Posizione delle sonde

- **Pannello:** parte alta del pannello, all'uscita dell'aria calda.
- **Stanza:** a pavimento, nel punto di ripresa. È la sonda che misura la temperatura dell'aria che entra nel pannello.
