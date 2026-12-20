// CollettoreSolare.ino ########################################################### 
/* Collettore solare ad aria calda - firmware v1.0

  Controlla un collettore solare ad aria calda: misura la temperatura del pannello e quella
  della stanza con due sonde DS18B20 e regola la velocità di una ventola centrifuga pilotando
  con 4 relè in cascata il selettore di un regolatore a 5 velocità (tipo Vortice SCRR5L).
  Due valvole a farfalla (una in ingresso, una in uscita), mosse da servomotori SG90,
  chiudono i condotti quando la ventola è spenta.

  Micro: DOIT ESP32 DEVKIT V1
  Requisiti IDE: core "esp32" di Espressif 3.3.12 (o successivo 3.x), OneWire 2.3.8,
                 DallasTemperature 3.9.0, PubSubClient 2.8.

  Prima di compilare: copiare secrets.h.example in secrets.h e inserire i propri dati
  (WiFi, broker MQTT, indirizzi di rete, password OTA). secrets.h NON va pubblicato.

  Funzioni principali:
  1. Connessione WiFi/MQTT NON bloccante: la regolazione automatica continua anche se il
     broker o il WiFi non sono raggiungibili.
  2. Sonda pannello guasta (3 cicli consecutivi senza lettura valida): allarme MQTT e modalità
     di emergenza. Nelle ore di luce (ORA_INIZIO_GIORNO..ORA_FINE_GIORNO) valvole aperte e
     ventola a velocità media (LIVELLO_EMERGENZA); di notte ventola spenta e valvole chiuse.
     Se l'ora non è nota (nessuna sincronizzazione NTP) si comporta come di giorno.
  3. Topic MQTT di stato:
       <TOPIC_BASE>Allarme (retained) -> "OK" oppure elenco separato da virgole di
                                         SONDA_PANNELLO, SONDA_CASA, SOVRATEMPERATURA
       <TOPIC_BASE>Stato   (retained) -> "online" / "offline" (Last Will: lo pubblica il broker
                                         se il micro si blocca o perde la rete)
  4. Watchdog: se il programma si blocca per più di WDT_TIMEOUT_S secondi l'ESP32 si riavvia.
  5. Modalità manuale via MQTT (vedi più sotto).
  6. Avvio ventola: prima si seleziona la velocità con i relè, poi si dà alimentazione.
     In automatico, allo spegnimento, prima si ferma la ventola e poi si chiudono le valvole.
  7. Potenza stimata: (T pannello - T casa) * costante della velocità; 0 W se una sonda è guasta.
  8. Lettura sonde: al massimo 3 tentativi; se fallisce si tiene l'ultima lettura valida.
     85.0 °C (valore di reset del DS18B20) è accettato solo se confermato da una seconda lettura.
  9. All'avvio i due servo vengono chiusi uno alla volta (dimezza il picco di corrente).
 10. La libreria ServoESP32 (incompatibile col core 3.x) è sostituita dalla classe ServoLEDC
     inclusa nello sketch (50 Hz, 16 bit, impulsi 544..2400 µs per 0..180°).
 11. Interruttore BANCO_PROVA per provare il firmware su una seconda scheda senza disturbare
     quella in esercizio.

  Licenza: GPL-3.0-or-later (vedi file LICENSE nella radice del repository).
 */

//  ----------------------------------------------- impostazioni della temperatura ---------------------------------------------------

// Soglie di temperatura del pannello (°C) e isteresi per ogni livello di ventilazione.
// Si sale al livello successivo quando T >= soglia[livello] + isteresi[livello];
// si scende quando T <= soglia[livello-1] - isteresi[livello-1]. Un solo livello per volta.
// Valori messi a punto sul campo: soglie più basse = ventola più veloce a parità di temperatura.
//  LivelloVentilazione -->  0   1   2   3   4   5
int MassimoDutyLivello[] = {  26, 30, 35, 40, 45, 60, };
int IsteresiLivello[] =    {  1,  2,  2,  2,  2,  0,  };


float PortataAriaVelocita[]={0, 100.00, 120.00, 140.00, 166.00, 215.00};

int Duty;   // NB: contiene la temperatura del pannello (in °C, intera) usata per scegliere il livello

int LivelloVentilazione = 0;
// 0= Velocità 0 = Spento
// 1..5 = Velocità 1..5


//----------------------------------------------------------------------------------------------------------------
//----------- BANCO DI PROVA ---------------------------------------------------------------------------------------
// Togliere le due barre "//" davanti a #define BANCO_PROVA per provare il firmware su una SECONDA scheda
// mentre quella in esercizio è accesa: cambiano indirizzo IP, nome MQTT/OTA e topic
// (...CollettoreAriaCaldaTest/...), così le due schede non si disturbano e Home Assistant
// non riceve valori finti.
// PRIMA DELL'INSTALLAZIONE DEFINITIVA rimettere le "//" e ricompilare.

//#define BANCO_PROVA

#ifdef BANCO_PROVA
  #define NOME_DISPOSITIVO   "CollettoreSolareAriaCaldaTest"
  #define TOPIC_BASE         "Casa/CollettoreAriaCaldaTest/"
  #define IP_DISPOSITIVO     IP_SCHEDA_PROVA
#else
  #define NOME_DISPOSITIVO   "CollettoreSolareAriaCalda"
  #define TOPIC_BASE         "Casa/CollettoreAriaCalda/"
  #define IP_DISPOSITIVO     IP_SCHEDA
#endif


//----------------------------------------------------------------------------------------------------------------
//----------- Sicurezza / emergenza -------------------------------------------------------------------------------

#define LIVELLO_EMERGENZA        3      // velocità media usata se la sonda pannello è guasta (ore di luce)
#define ORA_INIZIO_GIORNO        8      // ore di luce per la modalità di emergenza: dalle 8:00 ...
#define ORA_FINE_GIORNO          17     // ... alle 16:59 (ora locale, con ora legale automatica)
#define SOGLIA_ALLARME_SOVRATEMP 70.0   // °C pannello oltre i quali si pubblica l'allarme SOVRATEMPERATURA
#define CICLI_PER_GUASTO         3      // letture consecutive fallite prima di dichiarare la sonda guasta
#define TENTATIVI_LETTURA        3      // tentativi per singola lettura di una sonda
#define WDT_TIMEOUT_S            60     // watchdog: riavvio se il programma resta bloccato oltre 60 s
#define TZ_INFO "CET-1CEST,M3.5.0,M10.5.0/3"   // fuso orario Italia con ora legale


//----------------------------------------------------------------------------------------------------------------
//-----------Costanti -----------------------------------------------------------------------

#define LedESP 2  // ESP32=GPIO02 Definizione del led sulla scheda ESP32
#define debug
#define debug1
#define debug2
#define debugMQTT
#define debugCentrifuga

// Costanti per il calcolo della potenza (W per °C di differenza) tarate a sentimento.
// Valori teorici = portata(m3/h) * 1,158 * 0,245 * 1,163 = portata * 0,32996:
//   livello 1 (100 m3/h) = 33.00   livello 2 (120 m3/h) = 39.60   livello 3 (140 m3/h) = 46.19
//   livello 4 (166 m3/h) = 54.77   livello 5 (215 m3/h) = 70.94
#define CostanteVelocita_5 70.94026695
#define CostanteVelocita_4 54.77248518
#define CostanteVelocita_3 33.47854669
#define CostanteVelocita_2 23.47854669
#define CostanteVelocita_1 13.47854669
#define CostanteVelocita_0 0

// ----------------------------------Per l'utilizzo dell'MQTT-----------------------------------------------------
#include "secrets.h"   // credenziali e indirizzi di rete (non pubblicare!)
#include <PubSubClient.h>
// ----------------------------------Per l'utilizzo del WiFi-----------------------------------------------------
#include <WiFi.h>
// ------------------------------------- Per utilizzo OTA:  -----------------------------------------------
#include <ArduinoOTA.h>
// ------------------------------------- Ora da internet (NTP) e watchdog ---------------------------------
#include <time.h>
#include <esp_task_wdt.h>
#include <esp_arduino_version.h>

#if ESP_ARDUINO_VERSION_MAJOR < 3
  #error "Questo sketch richiede il core ESP32 3.x (Gestore schede -> esp32 di Espressif Systems, versione 3.3.12 o successiva)"
#endif

// ----------------------------------------Per utilizzo servo motore -------------------------
// Sostituisce la libreria ServoESP32 (RoboticsBrno), che non è compatibile con il core ESP32 3.x
// perché usa ledcSetup()/ledcAttachPin(), rimosse dal core 3.0.
// Comportamento identico a ServoESP32: 50 Hz, risoluzione 16 bit, 0..180 gradi = impulso 544..2400 µs.
#define SERVO_FREQ_HZ   50
#define SERVO_RES_BIT   16
#define SERVO_MIN_US    544
#define SERVO_MAX_US    2400

class ServoLEDC {
  public:
    bool attach(int pin) {
      _pin = pin;
      _collegato = ledcAttach(pin, SERVO_FREQ_HZ, SERVO_RES_BIT);  // canale assegnato in automatico
      return _collegato;
    }
    void write(int gradi) {
      if (!_collegato) return;
      gradi = constrain(gradi, 0, 180);
      long us   = map(gradi, 0, 180, SERVO_MIN_US, SERVO_MAX_US);
      long duty = map(us, 0, 1000000L / SERVO_FREQ_HZ, 0, (1L << SERVO_RES_BIT) - 1);
      ledcWrite(_pin, (uint32_t)duty);
    }
  private:
    int  _pin = -1;
    bool _collegato = false;
};

const int N_SERVO = 2;  // numero servomotori collegati
static const int servosPins[N_SERVO] = {22, 23};  // Pin GPIO di collegamento servomotori
ServoLEDC servos[N_SERVO];


// ----------------------------------------Per utilizzo sensore di temperatura DS18b20 -------------------------
#include <OneWire.h>
#include <DallasTemperature.h>

#define ONE_WIRE_BUS1 16 // Pin di lettura sensore temperatura Pannello (punto alto, uscita aria verso casa)
#define ONE_WIRE_BUS2 4  // Pin di lettura sensore temperatura INTERNA CASA (a pavimento)

OneWire oneWire1(ONE_WIRE_BUS1);
OneWire oneWire2(ONE_WIRE_BUS2);
DallasTemperature sensors1(&oneWire1); // sonda Pannello
DallasTemperature sensors2(&oneWire2); // sonda Casa


// ----------------------------------------Definizione pin GPIO -------------------------

// Pin di uscita RELÈ di controllo velocità
const byte HS_SWITCH = 17; // generale alimentazione Ventola esterna (se tutti i relè sono off il regolatore è sulla velocità massima)

// Relè in cascata che agiscono sul selettore del regolatore (attivi bassi: LOW = eccitato)
const byte CENTRIFUGA_A = 5;  // velocità 1
const byte CENTRIFUGA_B = 18; // velocità 2
const byte CENTRIFUGA_C = 19; // velocità 3
const byte CENTRIFUGA_D = 21; // velocità 4  (tutti a riposo = velocità 5)

// Pin digitali di scorta
const byte SCORTA_ESTERNA_1 = 32; // scorta connettore bianco a dx del micro
const byte SCORTA_ESTERNA_2 = 33; // scorta connettore bianco a dx del micro


// ----------------------------------------Variabili condivise -------------------------

unsigned long tempSetInterval=10000;     // periodo di aggiornamento in millisecondi (automatico)
unsigned long Ultimo_tempSetInterval=0;  // variabile di supporto per temporizzare la rilevazione dei parametri

// variabili che contengono le temperature misurate (ultima lettura valida)
float temp = 0;    // Pannello
float temp1 = 0;   // Casa

// stato delle sonde
bool sondaPannelloGuasta = false;
bool sondaCasaGuasta = false;
int  erroriPannello = 0;
int  erroriCasa = 0;
String allarmeCorrente = "OK";

String StatoValvola="Chiusa";
bool alimentazioneVentola = false;   // stato di HS_SWITCH

float Watt = 0;

// Gestione connessioni non bloccante
unsigned long ultimoTentativoMQTT = 0;
const unsigned long intervalloTentativoMQTT = 10000;  // un tentativo di connessione al broker ogni 10 s
unsigned long ultimoTentativoWiFi = 0;
const unsigned long intervalloTentativoWiFi = 30000;
bool otaAvviato = false;
bool pubblicazioneInizialeFatta = false;


// Topic pubblicati:
char const* TopicCollettoreAriaCaldaWatt               = TOPIC_BASE "Watt";
char const* TopicCollettoreAriaCaldaTemperaturaInterna = TOPIC_BASE "TemperaturaInterna";
char const* TopicCollettoreAriaCaldaTemperaturaPannello= TOPIC_BASE "TemperaturaPannello";
char const* TopicCollettoreAriaCaldaIntNewDuty         = TOPIC_BASE "Airflow";
char const* TopicCollettoreAriaCaldaDuty               = TOPIC_BASE "Duty";   // contiene il livello 0-5
char const* TopicAllarme                               = TOPIC_BASE "Allarme"; // NUOVO (retained)
char const* TopicStato                                 = TOPIC_BASE "Stato";   // NUOVO (retained, Last Will)


/* Comandi in input da MQTT:

------------    "Casa/CollettoreAriaCalda/Manuale":
Manuale = 0 --> Modalità Automatica (valore all'avvio, comunicato al broker)
Manuale = 1 --> Modalità Manuale. In questa modalità il micro interpreta altri comandi:

------------    Casa/CollettoreAriaCalda/ValvolaAperta
                  --> Valore 1 --> Apre le valvole ma non accende la ventola
                  --> Valore 0 --> Spegne la ventola, attende 5 s e chiude le valvole

------------    Casa/CollettoreAriaCalda/VelocitaVentola
                  --> Valore 0..100 passato alla stessa funzione delle soglie usata in automatico
                      . Il livello sale/scende di uno per volta.
                      Funziona solo con valvola aperta; a valvola chiusa viene riportato a 0.

------------    Casa/CollettoreAriaCalda/SilentMode
                  --> Non più utilizzato

NB: in modalità manuale la sicurezza è affidata all'utente (l'allarme SOVRATEMPERATURA viene comunque pubblicato).
*/
char const* TopicManuale         = TOPIC_BASE "Manuale";
int Manuale = 0;
char const* TopicValvolaAperta   = TOPIC_BASE "ValvolaAperta";
int ValvolaAperta = 0;
char const* TopicVelocitaVentola = TOPIC_BASE "VelocitaVentola";
int VelocitaVentola = 0;
char const* TopicSilentMode      = TOPIC_BASE "SilentMode";


//----------------------------------------   FINE Definizioni Variabili -----------------------------------------------------


// -------------------- Definizioni prioritarie:
WiFiClient espClient;
void callback(char* topic, byte* payload, unsigned int length);

// ------------  Parametri di connessione all'indirizzo del server Broker MQTT e credenziali d'accesso ---
// MQTT_SERVER, MQTT_USER e MQTT_PASSWORD sono definiti in secrets.h
const char* clientId = NOME_DISPOSITIVO;
const char* clientUser = MQTT_USER;
const char* clientPassword = MQTT_PASSWORD;

PubSubClient client(MQTT_SERVER, 1883, callback, espClient);

//-------------- Parametri di accesso al WiFi di casa (in secrets.h) ----------------------------
// WIFI_SSID e WIFI_PSK sono definiti in secrets.h

//-------------- Parametri Configurazione Accesso al server OTA: aggiornamenti Over The Air ---
// Dal core 3.3.1 l'autenticazione OTA usa l'hash SHA256 della password (OTA_PASSWORD_SHA256 in secrets.h).
const char* OTA_Hash = OTA_PASSWORD_SHA256;


// Prototipi
void AvviaOTA();
void AvviaWatchdog();
bool ConnettiMQTT();
void GestisciConnessioni();
void CicloAutomatico();
void CicloManuale();
void LeggiTemperature();
bool LeggiSonda(DallasTemperature &sensore, float &valore);
void AggiornaAllarmi();
int  StatoGiorno();
void AvvicinaLivello(int obiettivo);
void ImpostaLivelloVentilazione(int temperatura);
void ControllaVentola(int livello);
void SetValve();
void ApriValvole();
void ChiudiValvole();
void AttesaConMQTT(unsigned long ms);
void PubblicaFloat(const char* topic, float valore);
void InviaMQTT();


//----------------------------------------   SETUP () -----------------------------------------------------

void setup() {

  pinMode(LedESP, OUTPUT);
  digitalWrite(LedESP, HIGH);   // Accende il LED a inizio setup

  // configura Relè di gestione ventilazione centrifuga
  pinMode(HS_SWITCH, OUTPUT);
  pinMode(CENTRIFUGA_A, OUTPUT);
  pinMode(CENTRIFUGA_B, OUTPUT);
  pinMode(CENTRIFUGA_C, OUTPUT);
  pinMode(CENTRIFUGA_D, OUTPUT);

  digitalWrite(HS_SWITCH, LOW);     // default: alimentazione generale Ventola off
  digitalWrite(CENTRIFUGA_A, HIGH); // default: off
  digitalWrite(CENTRIFUGA_B, HIGH); // default: off
  digitalWrite(CENTRIFUGA_C, HIGH); // default: off
  digitalWrite(CENTRIFUGA_D, HIGH); // default: off
  alimentazioneVentola = false;

  Serial.begin(115200);

  // Avvia la libreria delle temperature
  sensors1.begin();
  sensors2.begin();

  //-------------- Configurazione rete locale (IP, subnet, DNS: in secrets.h) ----------------------------
  IPAddress ip(IP_DISPOSITIVO);        // definiti in secrets.h
  IPAddress gateway(IP_GATEWAY);
  IPAddress subnet(IP_SUBNET);
  IPAddress primaryDNS(IP_DNS_1);
  IPAddress secondaryDNS(IP_DNS_2);
  WiFi.mode(WIFI_STA);
  WiFi.config(ip, gateway, subnet, primaryDNS, secondaryDNS);
  WiFi.setAutoReconnect(true);

  #ifdef debug
    Serial.println("Setup WiFi");
  #endif
  WiFi.begin(WIFI_SSID, WIFI_PSK);

  // Attende il WiFi al massimo 20 secondi: se non arriva si parte comunque
  // (la regolazione automatica non ha bisogno della rete, la connessione verrà ritentata nel loop)
  unsigned long inizioAttesa = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inizioAttesa < 20000) {
    #ifdef debug
      Serial.print(".");
    #endif
    delay(500);
  }
  #ifdef debug
    if (WiFi.status() == WL_CONNECTED) {
      Serial.print("Connesso con IP=");
      Serial.println(WiFi.localIP());
    } else {
      Serial.println("WiFi non disponibile: avvio comunque, riprovo nel loop");
    }
  #endif

  // Ora da internet (serve solo alla modalità di emergenza). Si sincronizza da sola quando c'è rete.
  configTzTime(TZ_INFO, "pool.ntp.org", "time.google.com");

  if (WiFi.status() == WL_CONNECTED) {
    AvviaOTA();
    #ifdef debug
      Serial.println("Avvio Setup MQTT");
    #endif
    ultimoTentativoMQTT = millis();
    ConnettiMQTT();
  }

  //------------------ setup Servo Motori----------------
  Serial.println("Avvio Setup Servomotori");
  for (int i = 0; i < N_SERVO; ++i) {
    if (!servos[i].attach(servosPins[i]))
    {
      Serial.print("Servomotore ");
      Serial.print(i);
      Serial.println(" Errore di collegamento");
    }
    else
    {
      Serial.print("Servomotore ");
      Serial.print(i);
      Serial.println(" OK!");
    }
  }
  // All'avvio la posizione reale delle valvole non è nota (es. riavvio con valvole aperte):
  // le chiudo UNA ALLA VOLTA, perché due SG90 che scattano insieme possono superare i 0,6 A
  // dell'alimentatore HLK-PM01 (condiviso con ESP32 e relè) e provocare un riavvio per calo di tensione.
  servos[0].write(0);
  delay(700);
  servos[1].write(0);
  delay(700);
  StatoValvola = "Chiusa";

  AvviaWatchdog();

  digitalWrite(LedESP, LOW);   // Spegne il LED a fine setup
}



// ################################################### loop Principale ##############################################
void loop() {
  esp_task_wdt_reset();          // "nutre" il watchdog

  GestisciConnessioni();         // WiFi + MQTT: non blocca mai a lungo
  if (client.connected()) {
    client.loop();
  }
  if (otaAvviato) {
    ArduinoOTA.handle();         // Verifico presenza di richiesta OTA Aggiornamento firmware
  }

  if (Manuale == 0)  // Modalità automatica
  {
    if (millis() - Ultimo_tempSetInterval > tempSetInterval)  // è ora di aggiornare in automatico
    {
      CicloAutomatico();
      Ultimo_tempSetInterval = millis();
    }
  }
  else
  {
    CicloManuale();
  }
}



//--------------------------------------------------------------------------------------------------------------------
//
//                      AREA FUNZIONI  Richiamate da Setup() e da Loop()
//
//--------------------------------------------------------------------------------------------------------------------


// ------------------------- MODALITA' AUTOMATICA -----------------------------------------------------------
void CicloAutomatico()
{
  digitalWrite(LedESP, HIGH);

  LeggiTemperature();

  if (!sondaPannelloGuasta)
  {
    // Funzionamento normale: livello in base alla temperatura del pannello
    Duty = (int)temp;
    ImpostaLivelloVentilazione(Duty);
    #ifdef debug
      Serial.print("Auto--> Temp pannello:"); Serial.print(temp); Serial.print("°C  Livello Ventilazione:"); Serial.println(LivelloVentilazione);
    #endif
  }
  else
  {
    // EMERGENZA: sonda pannello guasta. Di giorno (o se l'ora non è nota) velocità media per non far
    // surriscaldare il pannello; di notte spento.
    int giorno = StatoGiorno();
    int obiettivo = (giorno == 0) ? 0 : LIVELLO_EMERGENZA;
    AvvicinaLivello(obiettivo);
    #ifdef debug
      Serial.print("Auto--> EMERGENZA sonda pannello guasta. Giorno(1)/Notte(0)/Ora ignota(-1): ");
      Serial.print(giorno); Serial.print("  Livello Ventilazione:"); Serial.println(LivelloVentilazione);
    #endif
  }

  if (LivelloVentilazione == 0)
  {
    ControllaVentola(0);   // prima ferma la ventola...
    SetValve();            // ...poi chiude le valvole
  }
  else
  {
    SetValve();            // prima apre le valvole...
    ControllaVentola(LivelloVentilazione);   // ...poi regola la ventola
  }

  AggiornaAllarmi();
  InviaMQTT();

  digitalWrite(LedESP, LOW);
  #ifdef debug
    Serial.println("");
  #endif
}


// ------------------------- MODALITA' MANUALE -----------------------------------------------------------
void CicloManuale()
{
  // --- Valvole ---
  if (ValvolaAperta == 1)
  {
    if (StatoValvola != "Aperta")
    {
      #ifdef debug
        Serial.println("Manuale -> Valvola Aperta");
      #endif
      ApriValvole();
    }
  }
  else
  {
    if (StatoValvola != "Chiusa")
    {
      // Spegne davvero la ventola, aspetta che si fermi e poi chiude (una sola volta)
      LivelloVentilazione = 0;
      ControllaVentola(0);
      AttesaConMQTT(5000);
      #ifdef debug
        Serial.println("Manuale -> Valvola Chiusa");
      #endif
      ChiudiValvole();
    }
  }

  // --- Velocità (il valore passa nella stessa funzione delle soglie usata in automatico) ---
  if (VelocitaVentola == 0)
  {
    ImpostaLivelloVentilazione(0);      // scende di un livello per giro fino a spegnersi
  }
  else if (ValvolaAperta == 1)
  {
    ImpostaLivelloVentilazione(VelocitaVentola);
  }
  else
  {
    // a valvola chiusa la ventola non può girare: riporta il comando a 0
    VelocitaVentola = 0;
    if (client.connected()) client.publish(TopicVelocitaVentola, "0", false);
  }
  ControllaVentola(LivelloVentilazione);

  #ifdef debugCentrifuga
    Serial.print("  manuale VelocitaVentola: "); Serial.print(VelocitaVentola);
    Serial.print("  LivelloVentilazione: "); Serial.println(LivelloVentilazione);
  #endif

  // Pubblica MQTT
  LeggiTemperature();
  AggiornaAllarmi();
  InviaMQTT();
  AttesaConMQTT(2000); // Attende 2 secondi per evitare repentini cambi della velocità della ventola
}


// ------------------------- Lettura temperature ---------------------------------------------------------
// Se una sonda non dà una lettura valida si tiene l'ultima buona; dopo CICLI_PER_GUASTO
// fallimenti consecutivi la sonda viene dichiarata guasta.
void LeggiTemperature()
{
  float t;

  if (LeggiSonda(sensors1, t)) {
    temp = t;
    erroriPannello = 0;
    sondaPannelloGuasta = false;
  } else {
    if (erroriPannello < 1000) erroriPannello++;
    if (erroriPannello >= CICLI_PER_GUASTO) sondaPannelloGuasta = true;
    Serial.println("Lettura sonda PANNELLO fallita");
  }

  if (LeggiSonda(sensors2, t)) {
    temp1 = t;
    erroriCasa = 0;
    sondaCasaGuasta = false;
  } else {
    if (erroriCasa < 1000) erroriCasa++;
    if (erroriCasa >= CICLI_PER_GUASTO) sondaCasaGuasta = true;
    Serial.println("Lettura sonda CASA fallita");
  }
}

bool LeggiSonda(DallasTemperature &sensore, float &valore)
{
  bool visto85 = false;
  for (int i = 0; i < TENTATIVI_LETTURA; ++i)
  {
    sensore.requestTemperatures();          // ~750 ms con risoluzione 12 bit
    float t = sensore.getTempCByIndex(0);   // -127 = sonda scollegata / errore
    if (t > -50.0 && t < 125.0)
    {
      // 85.0 è anche il valore che il DS18B20 restituisce dopo un calo di tensione:
      // lo accetto solo se lo rileggo una seconda volta.
      if (t == 85.0 && !visto85) { visto85 = true; delay(100); continue; }
      valore = t;
      return true;
    }
    delay(200);
  }
  return false;
}


// ------------------------- Allarmi -----------------------------------------------------------------------
void AggiornaAllarmi()
{
  String a = "";
  if (sondaPannelloGuasta) a += "SONDA_PANNELLO";
  if (sondaCasaGuasta)     { if (a.length()) a += ","; a += "SONDA_CASA"; }
  if (!sondaPannelloGuasta && temp >= SOGLIA_ALLARME_SOVRATEMP) { if (a.length()) a += ","; a += "SOVRATEMPERATURA"; }
  if (a.length() == 0) a = "OK";

  if (a != allarmeCorrente) {
    Serial.print("ALLARME: "); Serial.println(a);
  }
  allarmeCorrente = a;
}


// ------------------------- Ora del giorno (per l'emergenza) ----------------------------------------------
// Restituisce 1 = ore di luce, 0 = notte, -1 = ora non nota (NTP mai sincronizzato)
int StatoGiorno()
{
  struct tm ora;
  if (!getLocalTime(&ora, 0)) return -1;
  return (ora.tm_hour >= ORA_INIZIO_GIORNO && ora.tm_hour < ORA_FINE_GIORNO) ? 1 : 0;
}


// Avvicina il livello all'obiettivo di un solo passo (avvio sempre graduale)
void AvvicinaLivello(int obiettivo)
{
  if (LivelloVentilazione < obiettivo)      LivelloVentilazione++;
  else if (LivelloVentilazione > obiettivo) LivelloVentilazione--;
}


// -------------------- Scelta del livello in base alla temperatura (con isteresi) --------------------------
// Si sale o si scende al massimo di un livello per chiamata.
void ImpostaLivelloVentilazione(int temperatura)
{
  int L = LivelloVentilazione;

  // scende se la temperatura è sotto la soglia del livello inferiore meno l'isteresi
  if (L > 0 && temperatura <= (MassimoDutyLivello[L - 1] - IsteresiLivello[L - 1]))
  {
    LivelloVentilazione = L - 1;
  }
  // sale se la temperatura supera la soglia del livello attuale più l'isteresi
  if (L < 5 && temperatura >= (MassimoDutyLivello[L] + IsteresiLivello[L]))
  {
    LivelloVentilazione = L + 1;
  }
}


// -------------------- Comando relè della ventola ---------------------------------------------------------
// Relè attivi bassi. Livello 1..4 = eccita il relè A..D, livello 5 = tutti a riposo (velocità massima).
void ControllaVentola(int livello)
{
  const byte rele[4] = {CENTRIFUGA_A, CENTRIFUGA_B, CENTRIFUGA_C, CENTRIFUGA_D};

  if (livello <= 0)
  {
    digitalWrite(HS_SWITCH, LOW);   // prima toglie l'alimentazione
    alimentazioneVentola = false;
    for (int i = 0; i < 4; i++) digitalWrite(rele[i], HIGH);
  }
  else
  {
    if (livello > 5) livello = 5;
    // prima seleziona la velocità...
    for (int i = 0; i < 4; i++) digitalWrite(rele[i], (i == livello - 1) ? LOW : HIGH);
    // ...poi, se era spenta, dà alimentazione (così non parte mai alla velocità massima)
    if (!alimentazioneVentola)
    {
      delay(200);                   // tempo di commutazione dei relè
      digitalWrite(HS_SWITCH, HIGH);
      alimentazioneVentola = true;
    }
  }

  #ifdef debugCentrifuga
    Serial.print("ControllaVentola "); Serial.println(livello);
  #endif
}


// ------------------------- Valvole (servomotori) -------------------------------------
void SetValve()
{
  if (LivelloVentilazione == 0)
  {
    #ifdef debug
      Serial.print("OFF + Valvola Chiusa - Stato= "); Serial.println(StatoValvola);
    #endif
    if (StatoValvola != "Chiusa") ChiudiValvole();
  }
  else
  {
    #ifdef debug
      Serial.print("ON + Valvola Aperta  - Stato= "); Serial.println(StatoValvola);
    #endif
    if (StatoValvola != "Aperta") ApriValvole();
  }
}

void ApriValvole()
{
  for (int gradi = 0; gradi <= 180; gradi++)
  {
    servos[0].write(gradi);
    servos[1].write(gradi);
    delay(10);
  }
  StatoValvola = "Aperta";
}

void ChiudiValvole()
{
  for (int gradi = 180; gradi >= 0; gradi--)
  {
    servos[0].write(gradi);
    servos[1].write(gradi);
    delay(10);
  }
  StatoValvola = "Chiusa";
}


// ------------------------- Attesa che continua a servire MQTT e watchdog ----------------------------------
void AttesaConMQTT(unsigned long ms)
{
  unsigned long inizio = millis();
  while (millis() - inizio < ms)
  {
    if (client.connected()) client.loop();
    esp_task_wdt_reset();
    delay(10);
  }
}


// ----------------  Funzione Invia MQTT  --------------------------------------
void PubblicaFloat(const char* topic, float valore)
{
  char buf[16];
  snprintf(buf, sizeof(buf), "%.2f", valore);
  client.publish(topic, buf, false);
}

void InviaMQTT()
{
  const float costanti[6] = {CostanteVelocita_0, CostanteVelocita_1, CostanteVelocita_2,
                             CostanteVelocita_3, CostanteVelocita_4, CostanteVelocita_5};
  int L = constrain(LivelloVentilazione, 0, 5);

  // Calcolo potenza (una sola volta, prima di pubblicare)
  if (sondaPannelloGuasta || sondaCasaGuasta) {
    Watt = 0;
  } else {
    Watt = (temp - temp1) * costanti[L];
  }
  if (Watt < 0) Watt = 0;

  #ifdef debug2
    Serial.print("Potenza:"); Serial.print(Watt); Serial.println("W ");
  #endif

  if (!client.connected()) return;   // senza broker si salta solo la pubblicazione

  PubblicaFloat(TopicCollettoreAriaCaldaWatt, Watt);
  if (!sondaPannelloGuasta) PubblicaFloat(TopicCollettoreAriaCaldaTemperaturaPannello, temp);
  if (!sondaCasaGuasta)     PubblicaFloat(TopicCollettoreAriaCaldaTemperaturaInterna, temp1);
  PubblicaFloat(TopicCollettoreAriaCaldaIntNewDuty, PortataAriaVelocita[L]);

  char buf[8];
  snprintf(buf, sizeof(buf), "%d", L);
  client.publish(TopicCollettoreAriaCaldaDuty, buf, false);

  client.publish(TopicAllarme, allarmeCorrente.c_str(), true);
}


// ----------------  Funzione callback: comandi in arrivo da MQTT  --------------------------------------
void callback(char* topic, byte* payload, unsigned int length)
{
  digitalWrite(LedESP, HIGH);

  // copia del payload in un buffer locale terminato
  char msg[16];
  unsigned int n = (length < sizeof(msg) - 1) ? length : sizeof(msg) - 1;
  memcpy(msg, payload, n);
  msg[n] = '\0';

  String topicStr = topic;

  //-----------     TopicManuale
  if (topicStr == TopicManuale)
  {
    if (msg[0] == '1')
    {
      Manuale = 1;
      #ifdef debugMQTT
        Serial.println("MQTT Attivazione Modalità Manuale --> ON");
      #endif
    }
    else
    {
      Manuale = 0;
      #ifdef debugMQTT
        Serial.println("MQTT Disattivazione Modalità Manuale --> OFF");
      #endif
      if (ValvolaAperta == 1)
      {
        ValvolaAperta = 0;
        #ifdef debugMQTT
          Serial.println("MQTT ValvolaAperta=0 per ritorno in Automatico");
        #endif
        client.publish(TopicValvolaAperta, "0", false);
      }
    }
  }

  //-----------     TopicValvolaAperta
  if (topicStr == TopicValvolaAperta)
  {
    if (msg[0] == '1')
    {
      if (Manuale == 1)
      {
        ValvolaAperta = 1;
        #ifdef debugMQTT
          Serial.println("MQTT Attivazione Valvola=1 --> ON");
        #endif
      }
      else
      {
        ValvolaAperta = 0;
        #ifdef debugMQTT
          Serial.println("MQTT Attivazione Valvola=1 Negata perchè non in Manuale");
        #endif
        client.publish(TopicValvolaAperta, "0", false);
      }
    }
    else
    {
      ValvolaAperta = 0;
      #ifdef debugMQTT
        Serial.println("MQTT Disattivazione valvola=0 --> OFF");
      #endif
    }
  }

  //-----------     TopicVelocitaVentola
  if (topicStr == TopicVelocitaVentola)
  {
    VelocitaVentola = atoi(msg);
    #ifdef debugMQTT
      Serial.print("MQTT Velocità Ventola ="); Serial.println(VelocitaVentola);
    #endif
  }

  //-----------     TopicSilentMode: non più in uso

  digitalWrite(LedESP, LOW);
}


// ----------------  Connessioni WiFi / MQTT non bloccanti  --------------------------------------
void GestisciConnessioni()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    if (millis() - ultimoTentativoWiFi > intervalloTentativoWiFi)
    {
      ultimoTentativoWiFi = millis();
      Serial.println("WiFi non connesso: nuovo tentativo");
      WiFi.reconnect();
    }
    return;
  }

  if (!otaAvviato) AvviaOTA();

  if (!client.connected() && millis() - ultimoTentativoMQTT > intervalloTentativoMQTT)
  {
    ultimoTentativoMQTT = millis();
    digitalWrite(LedESP, HIGH);
    ConnettiMQTT();
    digitalWrite(LedESP, LOW);
  }
}

bool ConnettiMQTT()
{
  Serial.print("Tentativo di connessione al Broker MQTT  clientId:");
  Serial.println(clientId);   // la password non viene più stampata

  // Last Will: se il micro sparisce, il broker pubblica "offline" (retained) sul topic Stato
  if (!client.connect(clientId, clientUser, clientPassword, TopicStato, 0, true, "offline"))
  {
    Serial.print("Connessione MQTT fallita, rc=");
    Serial.print(client.state());
    Serial.println(" (nuovo tentativo tra 10 s, la regolazione continua)");
    return false;
  }

  Serial.println("Connesso al server MQTT");
  client.publish(TopicStato, "online", true);
  client.subscribe(TopicManuale);
  client.subscribe(TopicValvolaAperta);
  client.subscribe(TopicVelocitaVentola);
  client.subscribe(TopicSilentMode);

  if (!pubblicazioneInizialeFatta)
  {
    // Dopo un riavvio: modalità automatica, valvola chiusa, velocità 0
    client.publish(TopicManuale, "0", false);
    client.publish(TopicVelocitaVentola, "0", false);
    client.publish(TopicValvolaAperta, "0", false);
    client.publish(TopicSilentMode, "0", false);
    pubblicazioneInizialeFatta = true;
  }
  client.publish(TopicAllarme, allarmeCorrente.c_str(), true);
  return true;
}


// ----------------  OTA  --------------------------------------
void AvviaOTA()
{
  #ifdef debug
    Serial.println("Avvio Setup OTA");
  #endif
  ArduinoOTA.setHostname(NOME_DISPOSITIVO);
  ArduinoOTA.setPasswordHash(OTA_Hash);
  ArduinoOTA.onStart([]() {
    String type;
    if (ArduinoOTA.getCommand() == U_FLASH)
      type = "sketch";
    else // U_SPIFFS
      type = "filesystem";
    Serial.println("Avvia aggiornamento " + type);
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    esp_task_wdt_reset();   // l'aggiornamento può durare decine di secondi: non far scattare il watchdog
    Serial.printf("Avanzamento: %u%%\r", (progress / (total / 100)));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed - Autorizzazione fallita");
    else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed - Inizializzazione fallita");
    else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed - Connessione fallita");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed - Ricezione fallita");
    else if (error == OTA_END_ERROR) Serial.println("End Failed - Chiusura fallita");
  });
  ArduinoOTA.begin();
  otaAvviato = true;
}


// ----------------  Watchdog (core ESP32 3.x)  --------------------------------------
void AvviaWatchdog()
{
  esp_task_wdt_config_t cfg;
  cfg.timeout_ms = WDT_TIMEOUT_S * 1000;
  cfg.idle_core_mask = (1 << 0);   // come da impostazione predefinita del core: sorveglia anche il task idle del core 0
  cfg.trigger_panic = true;        // allo scadere: riavvio
  if (esp_task_wdt_reconfigure(&cfg) != ESP_OK) {   // il core di solito lo ha già avviato: lo riconfiguro
    esp_task_wdt_init(&cfg);                         // altrimenti lo avvio
  }
  esp_task_wdt_add(NULL);   // sorveglia il task del loop()
}
