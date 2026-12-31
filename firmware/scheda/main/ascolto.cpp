// K3 ascolta sempre: ogni frase detta vicino a lui parte verso il server mentre la si dice, e il server la scarta se non lo chiama per nome.
// Con conf.voce a 0 registra solo a comando (dall'app o dal tasto). Mentre sta sentendo qualcuno non borbotta.
#include "scheda.h"
#include "esp_heap_caps.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>
#include <string.h>
enum { MAX = FREQ * 12, PRIMA = FREQ * 4 / 10, PEZZO = 1600 }; // fino a 12 secondi, con 0,4 secondi prima dell'inizio; pezzi da 0,1 secondi
volatile bool staSentendo = false; static int16_t *R; static EXT_RAM_BSS_ATTR int16_t PRE[PRIMA]; static volatile int nR = 0; static int pr = 0;
static volatile int fase = 0; // 0 aspetta, 1 a comando, 2 a voce, 3 finita, 4 non era voce
static volatile bool chiesto = false, aVoce = false, mostra = false; static bool detta = false; static float fondo = .004f; static int voce = 0, muto = 0, oggi = 0; static int64_t giorno = -1, dialogo = 0;
void ascoltaAdesso(void) { chiesto = true; }
void inDialogo(void) { dialogo = esp_timer_get_time() + 18000000; }
static void inizia(int f) { int n = 0; voce = muto = 0; detta = false; aVoce = f == 2; mostra = !aVoce || esp_timer_get_time() < dialogo; if (aVoce) for (int i = 0; i < PRIMA; i++) R[n++] = PRE[(pr + i) % PRIMA]; nR = n; fase = f; if (mostra) comanda("{\"t\":\"ascolta\",\"on\":true}"); }
void micBlocco(const int16_t *m, int n) { // ogni 10 ms; m è nullo mentre parla lui
  if (!R || fase > 2) return; if (chiesto && !fase) { chiesto = false; inizia(1); return; } if (!m) { if (!fase) voce = 0; else muto++; return; }
  float e = 0; for (int i = 0; i < n; i++) e += (float)m[i] * m[i]; e = sqrtf(e / n) / 32768; if (e < fondo) fondo += (e - fondo) * .2f; else fondo = fminf(.03f, fondo * 1.0008f + 1e-7f); bool parla = e > fmaxf(.005f, fondo * 2.4f);
  if (!fase) {
    for (int i = 0; i < n; i++) { PRE[pr] = m[i]; pr = (pr + 1) % PRIMA; } voce = parla ? voce + 1 : voce > 0 ? voce - 1 : 0; bool pronto = conf.voce && inRete(); staSentendo = pronto && voce > 5;
    if (voce > 14 && pronto) { int64_t g = esp_timer_get_time() / 86400000000LL; if (g != giorno) { giorno = g; oggi = 0; } if (oggi++ < 2000) inizia(2); } return; } // tetto di sicurezza al giorno, per una televisione dimenticata accesa
  int k = nR; if (k + n <= MAX) { memcpy(R + k, m, n * 2); nR = k + n; } if (parla) { voce++; muto = 0; if (voce > 8) detta = true; } else muto++;
  if (nR + n > MAX || (fase == 1 ? (detta && muto > 150) || (!detta && nR > FREQ * 8) : muto > 85)) fase = detta ? 3 : 4;
}
static void ricampiona(const int16_t *a, int n, int da, int quanti, int16_t *o) { // da 24 a 16 kHz, con un filtro a 7,3 kHz
  static float F[2][24]; static bool f = false; if (!f) { f = true; for (int p = 0; p < 2; p++) { float s = 0; for (int k = 0; k < 24; k++) { float x = k - 11 - p * .5f, h = fabsf(x) < 1e-4f ? .608f : sinf(3.14159265f * .608f * x) / (3.14159265f * x), w = .54f + .46f * cosf(3.14159265f * x / 12.5f); F[p][k] = h * w; s += F[p][k]; } for (float &v : F[p]) v /= s; } }
  for (int i = 0; i < quanti; i++) { int q = (da + i) * 3, j = q >> 1, p = q & 1; float s = 0; for (int k = 0; k < 24; k++) { int z = j + k - 11; if (z >= 0 && z < n) s += a[z] * F[p][k]; } o[i] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s); }
}
static void spedisce(void *) {
  static int16_t P[PEZZO]; for (;;) {
    while (!fase) vTaskDelay(pdMS_TO_TICKS(10)); int fatti = 0; bool ok = inRete(); if (ok) manda(aVoce ? "{\"t\":\"voce\",\"chiamato\":1}" : "{\"t\":\"voce\"}");
    for (;;) { int f = fase, n = nR, pronti = f > 2 ? n * 2 / 3 : (n - 24) * 2 / 3; int q = pronti - fatti; if (q > PEZZO) q = PEZZO; if (ok && q > 0 && (q == PEZZO || f > 2)) { ricampiona(R, n, fatti, q, P); ok = mandaVoce(P, q); fatti += q; continue; } if (f > 2) break; vTaskDelay(pdMS_TO_TICKS(15)); }
    bool buona = fase == 3; if (mostra) comanda("{\"t\":\"ascolta\",\"on\":false}"); if (ok) manda(buona ? "{\"t\":\"voce\",\"fine\":1}" : "{\"t\":\"voce\",\"via\":1}"); if (ok && buona && mostra && !aVoce) comanda("{\"t\":\"pensa\",\"on\":1}"); if (!ok && !aVoce) scritta("Non sono in rete", 3500);
    voce = 0; staSentendo = false; fase = 0;
  }
}
void ascoltoInizia(void) { R = (int16_t *)heap_caps_malloc(MAX * 2, MALLOC_CAP_SPIRAM); if (R) xTaskCreatePinnedToCore(spedisce, "spedisce", 8000, nullptr, 6, nullptr, 0); }
