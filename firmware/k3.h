// K3-T1, nucleo del firmware. Lo stesso codice gira sulla scheda e, compilato in WebAssembly, nel simulatore.
// Qui non c'è niente che dipenda dall'hardware: schermo, altoparlante, servo e sensori li collegherà il codice della scheda.
#pragma once
#include <stdint.h>
#ifdef __wasm__
#define K3_API extern "C" __attribute__((visibility("default")))
#else
#define K3_API extern "C"
#endif
enum { K3_W = 320, K3_H = 170 }; // ST7789 da 1,9 pollici, in orizzontale
enum { K3_SU = 30, K3_GIU = 20, K3_RIPOSO = 12 }; // gradi: quanto la testa può alzarsi e abbassarsi, e quanto sta alzata quando non c'è nessuno. Oltre, tocca il collo

K3_API void k3_init(uint32_t seme);
K3_API void k3_tick(float dt_ms);                 // pensa: chiamare spesso (20-60 volte al secondo)

// ---- ingressi ----
K3_API void k3_cmd(const char *json);             // comandi dal Mac, un oggetto JSON per volta
K3_API void k3_stimolo(const char *nome);         // "saluto", "sorriso", "botto"... (tabella in k3.cpp)
K3_API void k3_mic(float livello);                // volume dal microfono, 0..1, circa 30 volte al secondo
K3_API void k3_voce_da(float gradi);              // direzione della voce (+ = destra del droide)
K3_API void k3_viso(int presente, float gira, float alza, float grandezza, float piega);
K3_API void k3_radar(int presente, float gradi, float cm); // dal radar: direzione (+ = destra del droide) e distanza. Chiamare a ogni lettura, anche senza nessuno
K3_API void k3_mano(float gira, float alza);      // dove guardare quando c'è una mano
K3_API void k3_tocco(int fase, float x, float y); // 0 giù, 1 muove, 2 su; pixel dello schermo
K3_API void k3_ora(int ore, int minuti, int secondi);

// ---- uscite ----
K3_API void k3_disegna(void);                     // riempie k3_fb
K3_API uint8_t *k3_fb(void);                      // 320x170, un byte per pixel (intensità)
K3_API uint32_t k3_tinta(int riga, int intensita);// colore 0xRRGGBB di quel pixel
K3_API int k3_due(void);                          // 1 se lo schermo usa due colori: allora leggere anche k3_fb2 e usare k3_colore
K3_API int k3_piano(void);                        // 1 se k3_fb2 è vuoto: basta una tavola di 256 colori per riga pari e dispari
K3_API uint8_t *k3_fb2(void);                     // secondo piano, stessa misura di k3_fb
K3_API uint32_t k3_colore(int riga, int v, int w);// colore 0xRRGGBB dai due piani
K3_API void k3_audio(int16_t *out, int n, int freq); // campioni per l'altoparlante
K3_API int k3_parla(void);                        // 1 se sta emettendo suoni
K3_API float k3_gira(void);                       // servo: gradi, + = destra del droide
K3_API float k3_inclina(void);                    // servo: gradi, + = in su, da -K3_GIU a K3_SU. Già morbido: mandarlo al servo com'è, almeno 50 volte al secondo
K3_API int k3_luce(void);
enum { K3_LED = 7 };
K3_API uint8_t *k3_luci(void);                    // 7 LED, rosso verde blu. 0-3: i quattro dietro la colonna del petto, dall'alto in basso; 4-6: quelli a destra, dall'alto in basso. Chiamare 30-60 volte al secondo
K3_API float k3_stato(int quale);                 // 0 umore -1..1, 1 energia 0..1, 2 confidenza 0..1, 3 offeso 0/1
K3_API const char *k3_vivo(void);                 // specchio: lo stato del momento in una riga JSON di circa 200 caratteri, da mandare a un altro motore
K3_API void k3_segui(const char *vivo);           // specchio: questo motore smette di decidere da solo e ripete lo stato ricevuto. Dopo 4 secondi senza notizie torna libero
K3_API const char *k3_msg(void);                  // prossimo messaggio per il Mac, "" se non ce ne sono
