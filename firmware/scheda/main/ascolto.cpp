// Quando registrare una frase. Due modi: a comando (dall'app o dal tasto) oppure a voce, solo se il radar vede qualcuno vicino.
// A voce la frase va al server, che la butta via se non dice «K3»: per questo di serie è spento.
#include "scheda.h"
#include "esp_heap_caps.h"
#include "esp_attr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
enum { MAX = FREQ * 12, PRIMA = FREQ * 4 / 10 }; // fino a 12 secondi, con 0,4 secondi prima dell'inizio
static int16_t *R, *U; static EXT_RAM_BSS_ATTR int16_t PRE[PRIMA]; static int nR = 0, pr = 0; static volatile int fase = 0; // 0 aspetta, 1 registra a comando, 2 registra a voce, 3 spedisce
static volatile bool chiesto = false, aVoce = false; static bool detta = false; static float fondo = .004f; static int voce = 0, muto = 0; static SemaphoreHandle_t pronta; static int oggi = 0; static uint32_t giorno = 0;
void ascoltaAdesso(void) { chiesto = true; }
static void inizia(int f) { nR = 0; voce = muto = 0; detta = false; if (f == 2) { for (int i = 0; i < PRIMA; i++) R[nR++] = PRE[(pr + i) % PRIMA]; } fase = f; comanda("{\"t\":\"ascolta\",\"on\":true}"); }
void micBlocco(const int16_t *m, int n) { // ogni 10 ms
  if (!R || fase == 3) return; if (chiesto && !fase) { chiesto = false; inizia(1); return; } if (!m) { voce = 0; return; }
  float e = 0; for (int i = 0; i < n; i++) e += (float)m[i] * m[i]; e = sqrtf(e / n) / 32768; if (e < fondo) fondo += (e - fondo) * .2f; else fondo = fminf(.03f, fondo * 1.0008f + 1e-7f); bool parla = e > fmaxf(.006f, fondo * 2.6f);
  if (!fase) { for (int i = 0; i < n; i++) { PRE[pr] = m[i]; pr = (pr + 1) % PRIMA; } voce = parla ? voce + 1 : voce > 0 ? voce - 1 : 0; if (voce > 14 && conf.voce && inRete() && presenza(250)) { uint32_t g = (uint32_t)(xTaskGetTickCount() / pdMS_TO_TICKS(86400000)); if (g != giorno) { giorno = g; oggi = 0; } if (oggi++ < 300) inizia(2); } return; } // tetto: 300 frasi al giorno
  if (nR + n <= MAX) { memcpy(R + nR, m, n * 2); nR += n; } if (parla) { voce++; muto = 0; if (voce > 8) detta = true; } else muto++;
  bool fine = nR + n > MAX || (fase == 1 ? (detta && muto > 190) || (!detta && nR > FREQ * 8) : muto > 110); if (!fine) return;
  if (!detta) { fase = 0; voce = 0; comanda("{\"t\":\"ascolta\",\"on\":false}"); return; } aVoce = fase == 2; fase = 3; xSemaphoreGive(pronta);
}
static int ricampiona(const int16_t *a, int n, int16_t *o) { // da 24 a 16 kHz, con un filtro a 7,3 kHz
  static float F[2][24]; static bool f = false; if (!f) { f = true; for (int p = 0; p < 2; p++) { float s = 0; for (int k = 0; k < 24; k++) { float x = k - 11 - p * .5f, h = fabsf(x) < 1e-4f ? .608f : sinf(3.14159265f * .608f * x) / (3.14159265f * x), w = .54f + .46f * cosf(3.14159265f * x / 12.5f); F[p][k] = h * w; s += F[p][k]; } for (float &v : F[p]) v /= s; } }
  int m = n * 2 / 3, mx = 1; for (int i = 0; i < m; i++) { int q = i * 3, j = q >> 1, p = q & 1; float s = 0; for (int k = 0; k < 24; k++) { int z = j + k - 11; if (z >= 0 && z < n) s += a[z] * F[p][k]; } int v = (int)(s > 32767 ? 32767 : s < -32768 ? -32768 : s); o[i] = (int16_t)v; if (abs(v) > mx) mx = abs(v); }
  float g = fminf(12, 29000.f / mx); for (int i = 0; i < m; i++) o[i] = (int16_t)(o[i] * g); return m; // chi parla piano si sente lo stesso
}
static void spedisce(void *) { for (;;) { xSemaphoreTake(pronta, portMAX_DELAY); comanda("{\"t\":\"ascolta\",\"on\":false}"); int n = ricampiona(R, nR, U); inviaVoce(U, n, aVoce); voce = 0; fase = 0; } }
void ascoltoInizia(void) { R = (int16_t *)heap_caps_malloc(MAX * 2, MALLOC_CAP_SPIRAM); U = (int16_t *)heap_caps_malloc(MAX * 2, MALLOC_CAP_SPIRAM); pronta = xSemaphoreCreateBinary(); if (!R || !U) { R = nullptr; return; } xTaskCreatePinnedToCore(spedisce, "spedisce", 9000, nullptr, 5, nullptr, 0); }
