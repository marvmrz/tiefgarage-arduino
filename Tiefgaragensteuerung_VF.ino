/*
 * Tiefgaragensteuerung - Funktionsmodell
 * BauFix GmbH
 *
 * Board:    Arduino Uno
 * Bauteile: RFID-RC522, LCD 16x2 (I2C), Servo SG90 (Schranke),
 *           LED rot/gruen (Ampel), Ein-/Ausfahrtsensor, Service-Taster
 *
 * Bibliotheken: MFRC522, LiquidCrystal_I2C, Servo
 */

#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>

// Pins festlegen
#define PIN_RFID_SS     10
#define PIN_RFID_RST     9
// SPI fest: SCK=13, MOSI=11, MISO=12

#define PIN_LED_ROT      2
#define PIN_LED_GRUEN    3
#define PIN_SERVO        6

#define PIN_SENSOR_EIN   4   // LOW = Fahrzeug da
#define PIN_SENSOR_AUS   5
#define PIN_TASTER_SVC   7

// Servo: Winkel fuer auf/zu
#define SCHRANKE_ZU      0
#define SCHRANKE_AUF    90

// Parkplaetze
#define PLAETZE_MAX     80
int freiePlaetze     =  80;

// gueltige RFID-Chips (eigene IDs eintragen)
byte gueltigeIDs[][4] = {
  {0xDE, 0xAD, 0xBE, 0xEF},
  {0x12, 0x34, 0x56, 0x78}
};
const int anzahlGueltigeIDs = sizeof(gueltigeIDs) / sizeof(gueltigeIDs[0]);

// Objekte anlegen
MFRC522 rfid(PIN_RFID_SS, PIN_RFID_RST);
LiquidCrystal_I2C lcd(0x27, 16, 2);   // evtl. 0x3F
Servo schranke;


void setup() {
  Serial.begin(9600);

  // Ein- und Ausgaenge
  pinMode(PIN_LED_ROT,   OUTPUT);
  pinMode(PIN_LED_GRUEN, OUTPUT);
  pinMode(PIN_SENSOR_EIN, INPUT_PULLUP);
  pinMode(PIN_SENSOR_AUS, INPUT_PULLUP);
  pinMode(PIN_TASTER_SVC, INPUT_PULLUP);

  // RFID starten
  SPI.begin();
  rfid.PCD_Init();

  // LCD starten
  lcd.init();
  lcd.backlight();

  // Schranke zu, Ampel rot = Grundzustand
  schranke.attach(PIN_SERVO);
  schrankeSchliessen();
  ampelRot();

  anzeigeAktualisieren();
}


void loop() {

  // Service-Taster: Zaehler zuruecksetzen
  if (digitalRead(PIN_TASTER_SVC) == LOW) {
    freiePlaetze = PLAETZE_MAX;
    anzeigeAktualisieren();
    delay(500);   // entprellen
  }

  // Ausfahrt pruefen
  if (digitalRead(PIN_SENSOR_AUS) == LOW) {
    ausfahrt();
  }

  // Einfahrt pruefen
  if (digitalRead(PIN_SENSOR_EIN) == LOW) {
    einfahrt();
  }
}


// Einfahrt
void einfahrt() {
  // ohne Karte passiert nichts
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    return;
  }

  bool idGueltig = istIDGueltig(rfid.uid.uidByte);
  rfid.PICC_HaltA();

  // nur oeffnen wenn ID ok und noch Platz frei
  if (idGueltig && freiePlaetze > 0) {
    ampelGruen();
    schrankeOeffnen();

    freiePlaetze--;
    anzeigeAktualisieren();

    warteBisDurchfahrt(PIN_SENSOR_EIN);

    schrankeSchliessen();
    ampelRot();
  }
  else {
    // kein Zugang -> bleibt rot/zu
    ampelRot();
    schrankeSchliessen();
    if (!idGueltig) {
      meldung("Zugang verweigert", "Chip ungueltig");
    } else {
      meldung("Tiefgarage", "BELEGT");
    }
    delay(1500);
    anzeigeAktualisieren();
  }
}


// Ausfahrt
void ausfahrt() {
  schrankeOeffnen();

  // nicht ueber Maximum zaehlen
  if (freiePlaetze < PLAETZE_MAX) {
    freiePlaetze++;
  }
  anzeigeAktualisieren();

  warteBisDurchfahrt(PIN_SENSOR_AUS);

  schrankeSchliessen();
}


// gelesene ID mit Liste vergleichen
bool istIDGueltig(byte *uid) {
  for (int i = 0; i < anzahlGueltigeIDs; i++) {
    bool treffer = true;
    for (int j = 0; j < 4; j++) {
      if (uid[j] != gueltigeIDs[i][j]) {
        treffer = false;
        break;
      }
    }
    if (treffer) return true;
  }
  return false;
}


// warten bis Fahrzeug durch ist
void warteBisDurchfahrt(int sensorPin) {
  delay(500);
  while (digitalRead(sensorPin) == LOW) {
    delay(50);
  }
  delay(1000);   // kurz nachlaufen, dann zu
}


void ampelRot() {
  digitalWrite(PIN_LED_ROT,   HIGH);
  digitalWrite(PIN_LED_GRUEN, LOW);
}

void ampelGruen() {
  digitalWrite(PIN_LED_ROT,   LOW);
  digitalWrite(PIN_LED_GRUEN, HIGH);
}

void schrankeOeffnen() {
  schranke.write(SCHRANKE_AUF);
  delay(700);
}

void schrankeSchliessen() {
  schranke.write(SCHRANKE_ZU);
  delay(700);
}


// freie Plaetze anzeigen
void anzeigeAktualisieren() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Tiefgarage");
  lcd.setCursor(0, 1);
  lcd.print("Frei: ");
  lcd.print(freiePlaetze);
  lcd.print("/");
  lcd.print(PLAETZE_MAX);
}

// Text auf LCD ausgeben
void meldung(const char *zeile1, const char *zeile2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(zeile1);
  lcd.setCursor(0, 1);
  lcd.print(zeile2);
}
