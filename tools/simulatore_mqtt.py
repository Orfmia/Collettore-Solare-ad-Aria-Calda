#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Simulatore del collettore solare ad aria calda.

Pubblica sul broker MQTT gli stessi topic del firmware, con i dati di una giornata simulata,
per provare la dashboard di Home Assistant senza avere l'hardware (o in una giornata di pioggia).

Il simulatore riproduce la STESSA logica del firmware: soglie con isteresi, un livello alla volta
ogni 10 s, potenza = (T pannello - T stanza) * costante del livello, allarmi, modalità di emergenza.
Il modello termico (sole, pannello, stanza) è invece semplificato: serve solo a produrre curve
plausibili, non a prevedere le prestazioni reali.

Esempi:
  python3 simulatore_mqtt.py --broker 192.168.1.30 --utente mqtt_user --password xxx
  python3 simulatore_mqtt.py --broker 192.168.1.30 --scenario nuvoloso --accelerazione 120
  python3 simulatore_mqtt.py --stampa --scenario sereno            # nessun broker: scrive CSV su schermo
  python3 simulatore_mqtt.py --stampa --csv giornata.csv --giorni 1

Scenari: sereno | variabile | nuvoloso | guasto_sonda | sovratemperatura
Licenza: GPL-3.0-or-later
"""
import argparse
import csv
import math
import random
import sys
import time

# ---------------- Parametri identici al firmware ----------------
MASSIMO_DUTY = [26, 30, 35, 40, 45, 60]
ISTERESI = [1, 2, 2, 2, 2, 0]
PORTATA = [0, 100.0, 120.0, 140.0, 166.0, 215.0]
COSTANTI = [0, 13.47854669, 23.47854669, 33.47854669, 54.77248518, 70.94026695]
LIVELLO_EMERGENZA = 3
ORA_INIZIO_GIORNO, ORA_FINE_GIORNO = 8, 17
SOGLIA_SOVRATEMP = 70.0
CICLI_PER_GUASTO = 3
PASSO_S = 10  # il firmware regola ogni 10 s

SCENARI = ("sereno", "variabile", "nuvoloso", "guasto_sonda", "sovratemperatura")


def _ora(secondi):
    s = int(round(secondi)) % 86400
    return "%02d:%02d:%02d" % (s // 3600, (s // 60) % 60, s % 60)


def imposta_livello(livello, t_int):
    """Copia di ImpostaLivelloVentilazione(): al massimo un livello per chiamata."""
    nuovo = livello
    if livello > 0 and t_int <= MASSIMO_DUTY[livello - 1] - ISTERESI[livello - 1]:
        nuovo = livello - 1
    if livello < 5 and t_int >= MASSIMO_DUTY[livello] + ISTERESI[livello]:
        nuovo = livello + 1
    return nuovo


def avvicina(livello, obiettivo):
    return livello + (1 if livello < obiettivo else -1 if livello > obiettivo else 0)


class Collettore:
    """Modello semplificato di giornata invernale (dicembre, latitudine media Italia)."""

    def __init__(self, scenario, ora_inizio, seme=None):
        self.scenario = scenario
        self.rnd = random.Random(seme)
        self.t = ora_inizio * 3600.0          # secondi dall'inizio del giorno simulato
        self.t_ext = 6.0                      # temperatura esterna
        self.t_pan = 8.0
        self.t_stanza = 19.0
        self.livello = 0
        self.errori_pan = 0
        self.nuvole = 1.0                     # 1 = cielo sereno, 0 = coperto
        self.energia_kwh = 0.0
        self.t_pan = 8.0 + 40.0 * self.sole()   # se si parte di giorno il pannello è già caldo

    # irradianza normalizzata 0..1 (alba ~7:45, tramonto ~16:45)
    def sole(self):
        h = (self.t / 3600.0) % 24
        if not 7.75 < h < 16.75:
            return 0.0
        return math.sin(math.pi * (h - 7.75) / 9.0) ** 1.25

    def passo(self):
        dt = PASSO_S
        h = (self.t / 3600.0) % 24
        # copertura nuvolosa
        if self.scenario in ("sereno", "guasto_sonda", "sovratemperatura"):
            self.nuvole = 1.0
        elif self.scenario == "variabile":
            self.nuvole += self.rnd.uniform(-0.12, 0.12)
            self.nuvole = min(1.0, max(0.15, self.nuvole))
        elif self.scenario == "nuvoloso":
            self.nuvole = 0.05 + 0.03 * math.sin(h)
        s = self.sole() * self.nuvole

        # temperatura esterna: minimo all'alba, massimo alle 14
        self.t_ext = 5.0 + 5.0 * math.sin(math.pi * (h - 8.0) / 12.0) * (0.4 + 0.6 * self.nuvole) if 8 <= h <= 20 else 4.5

        # pannello: temperatura di equilibrio = esterna + guadagno solare / (1 + raffreddamento da portata)
        portata = PORTATA[self.livello]
        guadagno = 100.0 if self.scenario != "sovratemperatura" else 190.0
        t_eq = self.t_ext + s * guadagno / (1.0 + 0.0045 * portata)
        if self.livello == 0:  # valvole chiuse, aria ferma: il pannello si scalda e di notte si raffredda lentamente
            tau = 240.0
        else:
            tau = 140.0
        self.t_pan += (t_eq - self.t_pan) * dt / tau
        self.t_pan += self.rnd.uniform(-0.03, 0.03)

        # sonda guasta: nessuna lettura valida
        sonda_pan_ok = not (self.scenario == "guasto_sonda" and h >= 9.0)
        if sonda_pan_ok:
            self.errori_pan = 0
        else:
            self.errori_pan += 1
        guasto_pan = self.errori_pan >= CICLI_PER_GUASTO

        # logica del firmware
        if not guasto_pan:
            self.livello = imposta_livello(self.livello, int(self.t_pan))
        else:
            giorno = ORA_INIZIO_GIORNO <= h < ORA_FINE_GIORNO
            self.livello = avvicina(self.livello, LIVELLO_EMERGENZA if giorno else 0)

        watt = 0.0 if guasto_pan else max(0.0, (self.t_pan - self.t_stanza) * COSTANTI[self.livello])
        # stanza: l'abitazione è mantenuta intorno a 19 °C dall'impianto principale; il solare aggiunge qualche grado
        # (capacità termica equivalente 6 kWh/K)
        self.t_stanza += (19.0 - self.t_stanza) * dt / (6 * 3600.0)
        self.t_stanza += watt / 1000.0 * dt / 3600.0 / 6.0
        self.energia_kwh += watt / 1000.0 * dt / 3600.0

        allarmi = []
        if guasto_pan:
            allarmi.append("SONDA_PANNELLO")
        if not guasto_pan and self.t_pan >= SOGLIA_SOVRATEMP:
            allarmi.append("SOVRATEMPERATURA")
        allarme = ",".join(allarmi) if allarmi else "OK"

        self.t += dt
        return {
            "ora": _ora(self.t),
            "TemperaturaPannello": None if guasto_pan else round(self.t_pan, 2),
            "TemperaturaInterna": round(self.t_stanza, 2),
            "Watt": round(watt, 2),
            "Airflow": PORTATA[self.livello],
            "Duty": self.livello,
            "Allarme": allarme,
            "_energia_kwh": self.energia_kwh,
        }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--broker", default="localhost", help="indirizzo del broker MQTT (default: localhost)")
    ap.add_argument("--porta", type=int, default=1883)
    ap.add_argument("--utente")
    ap.add_argument("--password")
    ap.add_argument("--prefisso", default="Casa/CollettoreAriaCaldaTest/",
                    help="prefisso dei topic. Default: ...CaldaTest/ per non sporcare i dati reali. "
                         "Usa Casa/CollettoreAriaCalda/ solo se vuoi sovrascrivere i topic dell'impianto vero!")
    ap.add_argument("--scenario", choices=SCENARI, default="sereno")
    ap.add_argument("--accelerazione", type=float, default=60.0,
                    help="secondi simulati per secondo reale (default 60: un giorno in 24 minuti; 1 = tempo reale)")
    ap.add_argument("--ora-inizio", type=float, default=6.0, help="ora di inizio della simulazione (default 6.0)")
    ap.add_argument("--giorni", type=float, default=0, help="termina dopo N giorni simulati (0 = all'infinito)")
    ap.add_argument("--seme", type=int, default=None, help="seme casuale per ripetere la stessa giornata")
    ap.add_argument("--stampa", action="store_true", help="non usa il broker: stampa i dati (veloce, senza attese)")
    ap.add_argument("--csv", help="scrive i dati anche su un file CSV")
    args = ap.parse_args()

    if not args.prefisso.endswith("/"):
        args.prefisso += "/"

    sim = Collettore(args.scenario, args.ora_inizio, args.seme)
    client = None
    if not args.stampa:
        try:
            import paho.mqtt.client as mqtt
        except ImportError:
            sys.exit("Serve la libreria paho-mqtt:  pip install paho-mqtt")
        try:
            client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="SimulatoreCollettore")
        except AttributeError:            # paho-mqtt 1.x
            client = mqtt.Client(client_id="SimulatoreCollettore")
        if args.utente:
            client.username_pw_set(args.utente, args.password)
        client.will_set(args.prefisso + "Stato", "offline", qos=0, retain=True)
        client.connect(args.broker, args.porta, 60)
        client.loop_start()
        client.publish(args.prefisso + "Stato", "online", retain=True)
        print("Simulazione '%s' sul broker %s, prefisso %s" % (args.scenario, args.broker, args.prefisso))
        if "CaldaTest" not in args.prefisso:
            print("ATTENZIONE: stai scrivendo sui topic dell'impianto REALE.")

    colonne = ["ora", "TemperaturaPannello", "TemperaturaInterna", "Watt", "Airflow", "Duty", "Allarme"]
    out = csv.writer(open(args.csv, "w", newline="")) if args.csv else None
    if out:
        out.writerow(colonne)
    if args.stampa:
        print(",".join(colonne))

    passi_totali = int(args.giorni * 86400 / PASSO_S) if args.giorni else None
    n = 0
    try:
        while passi_totali is None or n < passi_totali:
            d = sim.passo()
            riga = [d[c] if d[c] is not None else "" for c in colonne]
            if out:
                out.writerow(riga)
            if args.stampa:
                if n % 30 == 0:  # una riga ogni 5 minuti simulati
                    print(",".join(str(x) for x in riga))
            else:
                for topic in ("Watt", "TemperaturaPannello", "TemperaturaInterna", "Airflow"):
                    if d[topic] is not None:      # come il firmware: sonda guasta = nessun valore
                        client.publish(args.prefisso + topic, "%.2f" % d[topic])
                client.publish(args.prefisso + "Duty", str(d["Duty"]))
                client.publish(args.prefisso + "Allarme", d["Allarme"], retain=True)
                if n % 30 == 0:
                    print("%s  pannello %5s °C  stanza %5.1f °C  livello %d  %6.0f W  %s" % (
                        d["ora"], d["TemperaturaPannello"] if d["TemperaturaPannello"] is not None else "--",
                        d["TemperaturaInterna"], d["Duty"], d["Watt"], d["Allarme"]))
                time.sleep(PASSO_S / args.accelerazione)
            n += 1
    except KeyboardInterrupt:
        print("\nInterrotto.")
    finally:
        if client:
            client.publish(args.prefisso + "Stato", "offline", retain=True).wait_for_publish()
            client.loop_stop()
            client.disconnect()
        print("Energia simulata: %.2f kWh" % sim.energia_kwh)


if __name__ == "__main__":
    main()
