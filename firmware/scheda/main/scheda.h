// K3-T1, programma della scheda (Waveshare ESP32-S3-AUDIO-Board). Il carattere sta in firmware/k3.cpp: qui c'è solo l'hardware.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "driver/i2c_master.h"
#include "k3.h"

// ---- piedini, da docs.waveshare.com/ESP32-S3-AUDIO-Board e hardware/pezzi-e-piedini.md
enum { P_LCD_CS = 3, P_LCD_CLK = 4, P_RADAR = 5, P_GIRA = 6, P_LCD_DC = 7, P_INCLINA = 8, P_LCD_DIN = 9, P_SCL = 10, P_SDA = 11, P_MCLK = 12, P_BCLK = 13, P_LRCK = 14, P_MIC = 15, P_VOCE = 16, P_LUCI = 38 };
enum { EX_LCD_RST = 0, EX_AMPLI = 8, EX_TASTO1 = 9, EX_TASTO2 = 10, EX_TASTO3 = 11 }; // sull'espansore TCA9555
enum { FREQ = 24000 };

// ---- main.cpp
extern i2c_master_bus_handle_t busI2C;
void espansore(int piedino, bool alto);
bool tasto(int piedino);
void prendi(void); void lascia(void);            // il motore è uno solo: chi lo tocca lo prende
struct Presa { Presa() { prendi(); } ~Presa() { lascia(); } };
void comanda(const char *json);                  // manda un comando al motore
void specchia(int secondi);                      // l'app chiede di vedere in diretta lo schermo di K3
void scritta(const char *testo, int ms);         // una frase sullo schermo
// ---- memoria.cpp
struct Conf { char server[80], chiave[80]; int zeroG, zeroI, versoG, versoI, versoR, voce, gira180; float usGrado; uint8_t led[7]; }; // voce: 1 = ascolta sempre e risponde se lo chiami
extern Conf conf;
void memoriaInizia(void); void memoriaSalva(void);
int retiNumero(void); bool rete(int i, char *nome, size_t n, char *pass, size_t m); void reteAggiungi(const char *nome, const char *pass);
void cuoreSalva(void); void cuoreRicorda(void);
// ---- gli altri
bool schermoInizia(void); bool audioInizia(void); bool corpoInizia(void); void reteInizia(void); void ascoltoInizia(void);
bool usbRiga(const char *riga);                  // una riga JSON dalla presa USB: installazione e prove
void corpoPasso(float ms); bool presenza(float cm); // qualcuno entro questa distanza negli ultimi secondi?
extern volatile float livelloMic; extern volatile int immaginiAlSecondo;
extern volatile bool staSentendo; void inDialogo(void); // ha appena risposto: per un po' non serve chiamarlo
void micBlocco(const int16_t *mono, int n);      // chiamata dall'audio ogni 10 ms
bool luciInizia(void); void luciPasso(void); void luceProva(int n);
void ascoltaAdesso(void);                        // registra una frase, come il pulsante del microfono nell'app
bool inRete(void); void manda(const char *json); bool mandaVoce(const int16_t *pcm16k, int n); void aggiorna(void);
const char *versione(void);
