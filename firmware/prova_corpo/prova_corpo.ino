// K3-T1, prova dei motori e del radar sulla scheda principale (Waveshare ESP32-S3-AUDIO-Board), prima di chiudere il corpo.
// Non è il programma definitivo: niente schermo, suoni o Wi-Fi. Serve a vedere se la testa si muove bene e se il radar ti segue.
//
// Arduino IDE: scheda "ESP32S3 Dev Module", "USB CDC On Boot: Enabled", Monitor seriale a 115200.
// Mai provato su una scheda vera. I piedini vengono dalle tabelle di Waveshare: controllare i nomi stampati.
//
//   GPIO6 (LCD_SDA3)  segnale del servo che gira la testa
//   GPIO8 (LCD_MISO)  segnale del servo che la inclina
//   GPIO5 (LCD_BL)    dal TX del radar. La retroilluminazione dello schermo va a 3V3
//   5 V e GND dei servo e del radar dalla presa USB, non dalla scheda. Condensatore da 1000 uF vicino ai servo
//
// Comandi dal Monitor seriale: c centro, a annuisci, n nega, d dubbio, s sonno, r segue il radar (sì/no),
//   g30 gira a 30 gradi, i20 inclina a 20 gradi, + e - spostano lo zero dell'ultimo asse mosso di un grado, z mostra gli zeri
#include <Arduino.h>
#include "moto.h"

static const int P_GIRA = 6, P_INCLINA = 8, P_RADAR = 5;
static const int VERSO_GIRA = 1, VERSO_INCLINA = 1, VERSO_RADAR = 1; // -1 se va al contrario
static const float US_GRADO = 10.5f;                                 // impulso per grado, da tarare: a g90 la testa deve stare a 90 gradi
static const float LATO = 90, SU = 30, GIU = -20;                    // oltre, la testa tocca il collo
static const float OCCHI = 47;                                       // altezza dei tuoi occhi sopra il piano, cm

static Asse aG = {}, aI = {}; static float zeroG = 0, zeroI = 0; static bool segue = false, ultimoI = false;
static void servo(int piedino, float gradi) { float us = stretto(1500 + gradi * US_GRADO, 500, 2500); ledcWrite(piedino, (uint32_t)(us / 20000 * 16383 + .5f)); } // 50 Hz, 14 bit
static void vai(float g, float i, float ms) { tragitto(aG, stretto(g, -LATO, LATO), ms); tragitto(aI, stretto(i, GIU, SU), ms); }

// ---- sequenze di prova: gradi di lato, gradi in su rispetto al riposo, durata, attesa prima della prossima
struct Passo { float g, i, ms, dopo; };
static const Passo ANNUISCI[] = {{0, -13, 270, 270}, {0, 5, 270, 270}, {0, -10, 270, 270}, {0, 0, 400, 0}}, NEGA[] = {{20, 0, 290, 290}, {-19, 0, 330, 330}, {15, 0, 300, 300}, {0, 0, 400, 0}},
  DUBBIO[] = {{15, 8, 1300, 1700}, {12, 11, 600, 700}, {-11, 6, 1300, 1700}, {0, 0, 900, 0}}, SONNO[] = {{0, -8, 1500, 1900}, {0, -15, 1200, 1500}, {0, -4, 260, 260}, {2, -12, 1300, 1700}, {0, -30, 2000, 0}};
static const float RIPOSO = 12; static const Passo *seq = nullptr; static int resta = 0; static uint32_t quando = 0;
#define FAI(S) (seq = S, resta = sizeof S / sizeof *S, quando = millis())

// ---- radar HLK-LD2450: 256000 baud, AA FF 03 00, tre persone da 8 byte (x, y, velocità, passo) e 55 CC. Il primo bit alto vuol dire positivo
static int16_t segno(uint8_t a, uint8_t b) { int v = (b & 0x7f) << 8 | a; return (int16_t)(b & 0x80 ? v : -v); }
static bool radar(float &gradi, float &cm) {
  static uint8_t b[30]; static int n = 0; bool nuovo = false;
  while (Serial1.available()) {
    uint8_t c = (uint8_t)Serial1.read(); static const uint8_t T[4] = {0xAA, 0xFF, 0x03, 0x00}; if (n < 4 && c != T[n]) { n = c == T[0]; b[0] = c; continue; } b[n++] = c; if (n < 30) continue; n = 0;
    if (b[28] != 0x55 || b[29] != 0xCC) continue; float meglio = 1e9f;
    for (int k = 0; k < 3; k++) { const uint8_t *p = b + 4 + k * 8; float x = segno(p[0], p[1]), y = segno(p[2], p[3]), d = sqrtf(x * x + y * y); if (y > 50 && d < meglio) { meglio = d; gradi = atan2f(x, y) * 57.29578f * VERSO_RADAR; cm = d / 10; nuovo = true; } }
  }
  return nuovo;
}

void setup() {
  Serial.begin(115200); Serial1.setRxBufferSize(512); Serial1.begin(256000, SERIAL_8N1, P_RADAR, -1);
  ledcAttach(P_GIRA, 50, 14); ledcAttach(P_INCLINA, 50, 14); servo(P_GIRA, 0); servo(P_INCLINA, 0); // da qui la testa va al centro: tenerla libera
  delay(800); vai(0, RIPOSO, 1200);
}
static void comando(const String &r) {
  char c = r[0]; float v = r.substring(1).toFloat();
  if (c == 'g' || c == 'i') { seq = nullptr; segue = false; ultimoI = c == 'i'; float g = c == 'g' ? v : aG.x, i = c == 'i' ? v : aI.x; vai(g, i, 500 + 12 * fabsf(c == 'g' ? g - aG.x : i - aI.x)); }
  else if (c == 'c') { seq = nullptr; segue = false; vai(0, 0, 900); } else if (c == 'a') FAI(ANNUISCI); else if (c == 'n') FAI(NEGA); else if (c == 'd') FAI(DUBBIO); else if (c == 's') FAI(SONNO);
  else if (c == 'r') { segue = !segue; Serial.println(segue ? "Seguo il radar" : "Radar fermo"); }
  else if (c == '+' || c == '-') (ultimoI ? zeroI : zeroG) += c == '+' ? 1 : -1;
  if (c == 'z' || c == '+' || c == '-') Serial.printf("zero gira %.0f, zero inclina %.0f\n", zeroG, zeroI);
}
void loop() {
  static uint32_t prima = millis(), stampa = 0; static String riga; uint32_t ora = millis(); static float g = 0, cm = 100;
  while (Serial.available()) { char c = (char)Serial.read(); if (c == '\n' || c == '\r') { if (riga.length()) comando(riga); riga = ""; } else if (riga.length() < 20) riga += c; }
  float rg, rc; if (radar(rg, rc)) { // si ripulisce dai salti, poi si muove solo se ne vale la pena
    g += (rg - g) * .35f; cm += (rc - cm) * .3f; if (ora - stampa > 500) { stampa = ora; Serial.printf("radar: %.0f gradi, %.0f cm\n", g, cm); }
    float su = stretto(atan2f(OCCHI - 16, cm) * 57.29578f, 0, SU), m = stretto(g, -88, 88); static float mg = 0, mi = 0;
    if (segue && !seq && (fabsf(m - mg) > (fabsf(aG.v) > 2.5f ? .5f : 4) || fabsf(su - mi) > 2.5f)) { mg = m; mi = su; vai(mg, mi, fmaxf(650, 420 + 15 * fabsf(mg - aG.x))); }
  }
  if (seq && (int32_t)(ora - quando) >= 0) { if (!resta) seq = nullptr; else { vai(seq->g, RIPOSO + seq->i, seq->ms); quando = ora + (uint32_t)seq->dopo; seq++; resta--; } }
  if (ora - prima < 10) return; float s = (ora - prima) / 1000.f; prima = ora; if (s > .05f) s = .05f;
  avanti(aG, s); avanti(aI, s); servo(P_GIRA, stretto(aG.x, -LATO, LATO) * VERSO_GIRA + zeroG); servo(P_INCLINA, stretto(aI.x, GIU, SU) * VERSO_INCLINA + zeroI);
}
