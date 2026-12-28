// K3-T1, movimenti morbidi della testa. Usato dal nucleo (k3.cpp) e dalla prova dei motori (prova_corpo/).
#pragma once
#include <math.h>
static inline float stretto(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
// Ogni spostamento è una curva unica (polinomio di quinto grado, a strappo minimo): parte e si ferma con velocità e accelerazione zero.
// Se cambia idea a metà strada la curva nuova riparte dalla velocità e dall'accelerazione di quel momento, quindi non c'è mai uno scatto.
// Niente spostamenti lentissimi: un servo piccolo ha un gioco di circa un grado e li farebbe a gradini. Meglio stare fermo e poi muoversi bene.
struct Asse { float x, v, a, c[6], T, t, meta; }; // posizione, velocità, accelerazione; curva in corso, durata, tempo trascorso, arrivo
static const float V_MAX = 260, A_MAX = 2600; // un servo da 9 g arriva a circa 500 gradi al secondo: qui resta comodo
static void curva(const Asse &k, float t, float *x, float *v, float *a) { const float *c = k.c; *x = c[0] + t * (c[1] + t * (c[2] + t * (c[3] + t * (c[4] + t * c[5])))); *v = c[1] + t * (2 * c[2] + t * (3 * c[3] + t * (4 * c[4] + t * 5 * c[5]))); *a = 2 * c[2] + t * (6 * c[3] + t * (12 * c[4] + t * 20 * c[5])); }
static void tragitto(Asse &k, float meta, float ms) { // prepara la curva fino a meta, in circa ms: di più se il servo non ce la farebbe
  float T = fmaxf(ms, 110) / 1000, d = meta - k.x; k.meta = meta; if (k.v * d > 0 && fabsf(k.v) > 8) T = stretto(T, .08f, fmaxf(.12f, 2.2f * d / k.v)); // già lanciato: arriva senza passare oltre
  for (int n = 0; n < 24; n++) {
    float h = d - k.v * T - k.a * T * T / 2, w = -k.v - k.a * T, z = -k.a, T2 = T * T, T3 = T2 * T, vm = 0, am = 0;
    k.c[0] = k.x; k.c[1] = k.v; k.c[2] = k.a / 2; k.c[3] = (10 * h - 4 * w * T + z * T2 / 2) / T3; k.c[4] = (-15 * h + 7 * w * T - z * T2) / (T3 * T); k.c[5] = (6 * h - 3 * w * T + z * T2 / 2) / (T3 * T2);
    for (int i = 1; i < 16; i++) { float x, v, a; curva(k, T * i / 16, &x, &v, &a); vm = fmaxf(vm, fabsf(v)); am = fmaxf(am, fabsf(a)); }
    if (vm <= fmaxf(V_MAX, fabsf(k.v) * 1.02f) && am <= fmaxf(A_MAX, fabsf(k.a) * 1.02f)) break; T *= 1.12f;
  }
  k.T = T; k.t = 0;
}
static void avanti(Asse &k, float s) { if (k.T <= 0) return; k.t += s; if (k.t >= k.T) { k.x = k.meta; k.v = k.a = k.T = 0; } else curva(k, k.t, &k.x, &k.v, &k.a); }
