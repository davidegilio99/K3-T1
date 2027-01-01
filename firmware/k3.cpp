// K3-T1, nucleo: carattere, faccia, voce e testa. Vedi k3.h.
#include "k3.h"
#ifdef ESP_PLATFORM // sulla scheda le trame grandi stanno nella memoria esterna; fb resta in quella veloce
#include "esp_attr.h"
#define LENTA EXT_RAM_BSS_ATTR
#else
#define LENTA
#endif
#include "font.h"
#include "moto.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float mix(float a, float b, float t) { return a + (b - a) * t; }
static uint32_t rs = 1;
static float rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xffffff) / 16777216.f; }
static float lun(float x, float y) { return sqrtf(x * x + y * y); }
static bool tono = false; static uint32_t tonP = 0x1a64dc, tonA = 0x96dcff, tonV = 0; static float tR[3] = {0, 0, 0}; // armonia scelta: tono profondo e tono acceso
static double now = 0; // millisecondi dall'accensione

// ---------------------------------------------------------------- emozioni
// o apertura, t palpebra, k inclinazione palpebra, b guancia, a asimmetria, h tono voce, v velocità voce, g testa su/giù, forma 0 normale 1 cuore 2 spirale 3 stella
struct Emo { const char *id; float o, t, k, b, a, h, v, g; uint32_t col; int forma; };
enum { NEUTRO, FELICE, CURIOSO, TRISTE, ARRABBIATO, SORPRESO, ASSONNATO, PENSIEROSO, CONFUSO, INNAMORATO, SPAVENTATO, STORDITO, FURBO, ANNOIATO, ENTUSIASTA, COMMOSSO, OFFESO, DIVERTITO, NEMO };
static const Emo EMO[NEMO] = {
  {"neutro", 1, 0, 0, 0, 0, 0, 1, 0, 0, 0},
  {"felice", 1, 0, 0, .42f, 0, 3, 1.12f, 6, 0, 0},
  {"curioso", 1.08f, .05f, .12f, 0, .2f, 2, 1.05f, 5, 0, 0},
  {"triste", .9f, .34f, -.28f, 0, 0, -5, .75f, -14, 0, 0},
  {"arrabbiato", 1, .36f, .34f, .12f, 0, -4, 1.2f, -6, 0xff4b3a, 0},
  {"sorpreso", 1.22f, 0, 0, 0, 0, 5, 1.2f, 10, 0, 0},
  {"assonnato", .9f, .62f, 0, .12f, 0, -7, .6f, -18, 0, 0},
  {"pensieroso", .95f, .22f, .1f, .1f, 0, 0, .95f, 9, 0, 0},
  {"confuso", 1.02f, .16f, -.2f, .14f, -.3f, 1, .9f, -3, 0, 0},
  {"innamorato", 1.02f, 0, 0, .34f, 0, 4, .95f, 7, 0xf08a86, 1},
  {"spaventato", .62f, .06f, -.2f, 0, .08f, 8, 1.35f, -10, 0x9fd8ff, 0},
  {"stordito", 1, 0, 0, 0, 0, -2, .8f, 0, 0, 2},
  {"furbo", .92f, .3f, .1f, .16f, .14f, 1, .95f, 3, 0, 0},
  {"annoiato", .95f, .5f, 0, 0, 0, -4, .72f, -4, 0, 0},
  {"entusiasta", 1.14f, 0, 0, .3f, 0, 6, 1.3f, 9, 0xffe07a, 3},
  {"commosso", 1.16f, .08f, -.22f, .16f, 0, 1, .8f, -3, 0, 0},
  {"offeso", .85f, .46f, .2f, 0, 0, -3, .85f, -8, 0, 0},
  {"divertito", .92f, 0, 0, .62f, 0, 4, 1.25f, 4, 0, 0},
};
static int emoId(const char *s) { for (int i = 0; i < NEMO; i++) if (!strcmp(s, EMO[i].id)) return i; return -1; }

// ---------------------------------------------------------------- parole sonore
// curva: tratti separati da |, punti "millisecondi,altezza(0-100)", e davanti al tratto la lettera della voce: f fischio, n note, t trillo, v morbido, u urlo, c elettrico
struct Parola { char id[16]; char c[200]; char n[40]; }; // n: che cosa significa, per i sottotitoli
#ifdef ESP_PLATFORM // l'originale resta nella flash, la copia che si può cambiare nella memoria esterna
#define PAR_FISSE static const Parola PAR0[112]
#else
#define PAR_FISSE static Parola PAR[112]
#endif
#include "parole.h"
#ifdef ESP_PLATFORM
static LENTA Parola PAR[112];
#endif
static int parId(const char *s) { for (int i = 0; i < nPar; i++) if (!strcmp(s, PAR[i].id)) return i; return -1; }

// ---------------------------------------------------------------- configurazione
enum { PURO, METALLICO, RUVIDO, FISCHIO, DROIDE };
static struct { int timbro; float tono, vel, vol, chiac, sonno; uint32_t col; bool fifone, brontolone, affettuoso; float occhi, vita; bool sott; float led; } cfg = {DROIDE, 0, 1, .7f, 3, 5, 0xd9c65a, false, false, false, 47, 6, true, 6}; // occhi: altezza dei tuoi sopra il piano, cm. vita: quanto si muove da solo, 0-10

// ---------------------------------------------------------------- messaggi verso il Mac
static LENTA char coda[24][220]; static int qa = 0, qb = 0;
static void msg(const char *s) { snprintf(coda[qb], sizeof coda[0], "%s", s); qb = (qb + 1) % 24; if (qb == qa) qa = (qa + 1) % 24; }
const char *k3_msg(void) { if (qa == qb) return ""; const char *s = coda[qa]; qa = (qa + 1) % 24; return s; }

// ---------------------------------------------------------------- voce
// una frase diventa una lista di punti (tempo, altezza) divisi in tratti; k3_audio la suona
struct Punto { float t, p; }; struct Tratto { int a, n; char v; unsigned s; }; // v voce, s seme: la stessa parola fa sempre gli stessi salti
static Punto PT[640]; static Tratto TR[200]; static int nP = 0, nT = 0;
static double festaFino = 0; static float altVoce = 0; // altVoce: altezza del suono in questo momento, 0..1
static double vt = 0; static int vi = 0; static bool parla = false, orecchie = false; static double orecchieFino = 0; static float fraseLen = 0, vSemi = 0, vVel = 1, livOut = 0;
static double fineParla = -9999;
static void tratto(char v = 'f', unsigned s = 1) { if (nT < 200) TR[nT++] = {nP, 0, v, s}; }
static void punto(float t, float p) { if (nP < 640 && nT) { PT[nP++] = {t, p}; TR[nT - 1].n++; } }
// la stessa parola non suona mai identica (tempo, ampiezza, piega), ma la sagoma resta riconoscibile
static float addCurva(const char *c, float t0) {
  float fine = t0, kt = .86f + rnd() * .36f, kp = .8f + rnd() * .42f, su = (rnd() - .5f) * 12, piega = (rnd() - .5f) * 14; unsigned seme = 5381; for (const char *q = c; *q; q++) seme = seme * 33 + (unsigned char)*q; bool nuovo = true;
  while (*c) {
    if (*c == '|') { nuovo = true; c++; continue; }
    if (*c == ' ') { c++; continue; }
    if (nuovo) { nuovo = false; tratto(strchr("fntvuc", *c) ? *c++ : 'f', seme += 7919); }
    char *e; float t = strtof(c, &e); if (e == c) break; c = e; if (*c == ',') c++;
    float p = strtof(c, &e); if (e == c) break; c = e; punto(t0 + t * kt, clampf(50 + (p - 50) * kp + su + piega * (t / 400 - .5f), 2, 100)); fine = t0 + t * kt;
  }
  return fine;
}
// numeri: decine gravi, unità acute, tanti colpi quanto vale la cifra; zero = nota lunga
static float addNumero(int n, float t) {
  char d[8]; snprintf(d, sizeof d, "%d", n % 1000); int L = (int)strlen(d); float f = t;
  for (int i = 0; i < L; i++) {
    float p = L - 1 - i ? 34 : 72; int v = d[i] - '0';
    if (!v) { tratto(); punto(t, p); punto(t + 240, p); f = t + 240; t += 300; }
    for (int j = 0; j < v; j++) { tratto(); punto(t, p); punto(t + 55, p + 5); f = t + 55; t += 95; }
    t += 130;
  }
  return f;
}
// borbottio inventato: risponde al ritmo di quello che ha sentito, con le voci dell'umore del momento
static int emo = NEUTRO;
static float addBorbottio(int sillabe, float t) {
  const char *V = emo == ARRABBIATO || emo == OFFESO ? "uvucf" : emo == SPAVENTATO ? "utfuf" : emo == TRISTE || emo == ASSONNATO || emo == ANNOIATO || emo == COMMOSSO ? "vfvfv" : emo == INNAMORATO ? "vftvf" : "fnnftnfcv";
  int nv = (int)strlen(V); float p = 50 + rnd() * 22, f = t;
  for (int i = 0; i < sillabe; i++) {
    char v = V[(int)(rnd() * nv) % nv]; float d = (v == 'n' || v == 't' ? 110 + rnd() * 190 : v == 'v' ? 110 + rnd() * 150 : 45 + rnd() * 130), q = clampf(p + (rnd() - .45f) * 52, 24, 98);
    tratto(v, (unsigned)(rnd() * 1e6f)); punto(t, p); if (v == 'f' && rnd() < .5f) punto(t + d * .5f, clampf(p + (rnd() - .4f) * 60, 20, 100)); punto(t + d, q);
    p = clampf(q + (rnd() - .5f) * 24, 30, 92); f = t + d; t = f + 18 + rnd() * 45;
  }
  return f;
}
// canticchia una melodia inventata sulla scala pentatonica
static float addMotivo(int note, float t) {
  static const int S[] = {0, 2, 4, 7, 9, 12, 14, 16}; int g = 2 + (int)(rnd() * 3); float base = 34 + rnd() * 12, bat = 150 + rnd() * 70, f = t;
  for (int i = 0; i < note; i++) { float p = base + S[g] * 25 / 12.f, d = bat * (rnd() < .3f || i == note - 1 ? 1.7f : .8f); tratto(); punto(t, p); punto(t + d, p + (i == note - 1 ? 1.5f : 0)); f = t + d; t = f + 45; g += (int)(rnd() * 5) - 2; g = g < 0 ? 1 : g > 7 ? 6 : g; }
  return f;
}
static float fraseT = 0;
// sottotitoli: quello che dice, parola per parola, con il momento in cui comincia ognuna
static struct { char t[260]; struct { short a, b; float da; } w[12]; int n; double fine; } SO = {"", {}, 0, 0};
static void sottotitolo(const char *s) {
  if (!*s || SO.n >= 12) return; size_t l = strlen(SO.t), k = strlen(s); if (l + k + 3 > sizeof SO.t) return; bool capo = !l || SO.t[l - 1] == '?' || SO.t[l - 1] == '!'; if (l) { if (!capo) SO.t[l++] = ','; SO.t[l++] = ' '; }
  memcpy(SO.t + l, s, k + 1); if (!capo && s[0] >= 'A' && s[0] <= 'Z' && !(s[1] >= '0' && s[1] <= '9')) SO.t[l] = (char)(s[0] + 32); SO.w[SO.n].a = (short)l; SO.w[SO.n].b = (short)(l + k); SO.w[SO.n++].da = fraseT;
}
static void fraseInizio() { nP = nT = 0; fraseT = 0; SO.n = 0; SO.t[0] = 0; }
static void fraseVia() {
  vt = -30; vi = 0; parla = nT > 0; fraseLen = fraseT; vSemi = cfg.tono + EMO[emo].h + (rnd() - .5f) * 1.6f; vVel = cfg.vel * EMO[emo].v * (.95f + rnd() * .1f);
}
static void suona(const char *ids) { if (orecchie) return; // mentre ti ascolta non fa nessun suono
  // parole separate da spazi; ~3 = borbottio di tre sillabe, ^5 = motivetto di cinque note
  fraseInizio(); char b[160]; snprintf(b, sizeof b, "%s", ids); char out[200] = "{\"t\":\"suono\",\"frase\":["; bool primo = true;
  for (char *w = strtok(b, " "); w; w = strtok(nullptr, " ")) {
    int i = parId(w);
    if (i >= 0) sottotitolo(PAR[i].n); else if (*w == '^') sottotitolo("Canticchio"); else if (*w >= '0' && *w <= '9') sottotitolo(w); else if (*w == '~' && !SO.n) sottotitolo("Bip bop"); // un borbottio da solo; in mezzo alle parole non conta
    if (i >= 0) fraseT = addCurva(PAR[i].c, fraseT) + 130; else if (*w == '~') fraseT = addBorbottio(atoi(w + 1), fraseT) + 130; else if (*w == '^') fraseT = addMotivo(atoi(w + 1), fraseT) + 130; else if (*w >= '0' && *w <= '9') fraseT = addNumero(atoi(w), fraseT) + 130; else continue;
    size_t l = strlen(out); snprintf(out + l, sizeof out - l, "%s\"%s\"", primo ? "" : ",", w); primo = false;
  }
  if (primo) return; size_t l = strlen(out); snprintf(out + l, sizeof out - l, "]}"); msg(out); fraseVia();
}
int k3_parla(void) { return parla; }
static float seno(float f) { f -= floorf(f); return sinf(f * 6.2831853f); }
static unsigned mesc(unsigned x) { x ^= x >> 13; x *= 0x5bd1e995u; x ^= x >> 15; return x; }
// Una voce per tratto. Tutto è calcolato qui: nessuna registrazione.
void k3_audio(int16_t *out, int n, int freq) {
  static float ph = 0, pm = 0, lp = 0, inc = 0, env = 0, p2 = 0, p3 = 0, tv = 0, cont = 0, corr = 0, rum = 0; static LENTA float eco[2400]; static int ult = -1, passo = -1, ie = 0; static char prec = 'f'; static bool legato = false; /* il tratto parte dall'altezza del precedente e scivola */ static float salto = 1;
  float dt = 1000.f / freq, picco = 0; const bool dro = cfg.timbro == DROIDE; const float baseHz = dro ? 300 : 220, tetto = freq * .42f; const int r1 = (int)fminf(2399, freq * .031f), r2 = (int)fminf(2399, freq * .047f);
  for (int i = 0; i < n; i++) {
    float s = 0;
    if (parla) {
      vt += dt * vVel;
      while (vi < nT && (TR[vi].n < 1 || vt > PT[TR[vi].a + TR[vi].n - 1].t + 30)) vi++;
      if (vi >= nT) { if (vt > fraseLen + 60) { parla = false; fineParla = now; env = 0; } }
      else {
        const Tratto &T = TR[vi]; const Punto *p = PT + T.a; int m = T.n; float t = (float)vt;
        if (t >= p[0].t) {
          bool capo = ult != vi; if (capo) { legato = ult == vi - 1 && vi && t - PT[TR[vi - 1].a + TR[vi - 1].n - 1].t < 75; ult = vi; ph = pm = p2 = p3 = 0; env = 0; tv = 0; passo = -1; cont = 1; salto = 1; }
          if (!(i & 15) || capo) { int j = 0; while (j < m - 2 && t > p[j + 1].t) j++; float q = p[0].p; if (m > 1) q = mix(p[j].p, p[j + 1].p, clampf((t - p[j].t) / fmaxf(p[j + 1].t - p[j].t, 1), 0, 1)); inc = baseHz * exp2f(q / 25 + vSemi / 12); altVoce = q / 100; if (capo && !(corr > 0 && legato && (T.v == 'v' || prec == 'v'))) corr = inc; if (capo) prec = T.v; }
          corr += (inc - corr) * clampf(dt / (legato && T.v == 'v' && tv < 90 ? 26 : 12), 0, 1); tv += dt; // l'altezza scivola: le curve restano tonde
          float hz = corr, fine = p[m - 1].t, g = clampf(t > fine ? 1 - (t - fine) / 26 : 1, 0, 1);
          switch (T.v) {
            case 'n': { // gradini di 42 ms con salti sempre uguali per la stessa parola, e sotto una seconda voce che ondeggia
              int k = (int)(tv / 42); if (k != passo) { static const int8_t S[] = {0, 5, -4, 9, 0, -7, 12, 3, -2, 7}; passo = k; unsigned h = mesc(T.s + k * 977u); salto = k ? exp2f(S[h % 10] / 12.f) : 1; cont = inc; }
              float u = tv - k * 42, a = clampf(u / 3, 0, 1) * clampf((40 - u) / 4, 0, 1); hz = fminf(cont * salto, tetto); ph += hz / freq; ph -= floorf(ph);
              p2 += corr * .46f * (1 + .16f * seno(tv * .011f)) / freq; p2 -= floorf(p2); s = seno(ph) * .3f * a + seno(p2) * .12f; break; }
            case 't': { float w = seno(tv * .0145f); hz = fminf(corr * exp2f(w * .3f), tetto); ph += hz / freq; ph -= floorf(ph); s = (seno(ph) + .12f * seno(2 * ph)) * .37f * (.72f + .28f * w); break; }
            case 'v': { // morbido: è lo stesso fischio degli altri, sulla stessa linea, che si scurisce e lascia uscire l'ottava sotto. Nasce fischio e torna fischio, così si lega a quello che viene prima e dopo
              float lun2 = fine - p[0].t, ap = fminf(55, lun2 * .35f), m2 = clampf((t - p[0].t) / ap, 0, 1) * clampf((fine + 18 - t) / ap, 0, 1); m2 = m2 * m2 * (3 - 2 * m2);
              hz = corr * (1 + (.004f + .011f * clampf(tv / 260, 0, 1)) * seno(tv * .0058f)); p2 += hz * .5f / freq; p2 -= floorf(p2); ph = 2 * p2; // le due onde nascono dalla stessa fase: restano sempre fuse
              s = seno(ph) * (.34f - .13f * m2) + seno(p2) * .27f * m2 + seno(3 * p2) * .035f * m2 + .035f * seno(2 * ph) * (1 - m2); break; }
            case 'u': { // urlo: l'altezza trema una novantina di volte al secondo, con un po' di fiato
              rum += (rnd() * 2 - 1 - rum) * clampf(dt * 2.2f, 0, 1); p2 += (84 + 14 * seno(tv * .003f)) / freq; p2 -= floorf(p2); hz = fminf(corr * exp2f(.55f * seno(p2) + .95f * rum), tetto); ph += hz / freq; ph -= floorf(ph); p3 += fminf(hz * 1.51f, tetto) / freq; p3 -= floorf(p3);
              float a = .62f + .38f * seno(p2 + .25f); s = (seno(ph) * .36f + seno(p3) * .17f + .12f * rum * seno(ph)) * a; break; }
            case 'c': { p2 += 148.f / freq; p2 -= floorf(p2); ph += hz / freq; ph -= floorf(ph); s = sinf(ph * 6.2831853f + 2.1f * seno(p2)) * .27f + seno(2 * ph) * .05f; break; }
            default: { float amp = .34f;
              if (cfg.timbro == METALLICO) { pm += inc * 2.7f / freq; pm -= floorf(pm); hz += 420 * seno(pm); }
              if (cfg.timbro == FISCHIO) { pm += 17.f / freq; hz += 34 * seno(pm); }
              if (dro) hz *= 1 + .006f * seno(tv * .03f);
              ph += hz / freq; ph -= floorf(ph);
              if (cfg.timbro == RUVIDO) { lp += ((ph < .5f ? 1.f : -1.f) - lp) * clampf(6.28f * 2200 / freq, 0, 1); s = lp * .2f; }
              else if (cfg.timbro == FISCHIO) s = (fabsf(ph * 4 - 2) - 1) * amp; else s = seno(ph) * amp + (dro ? .035f * seno(2 * ph) : 0); }
          }
          env = fminf(1, env + dt / 6); s *= env * g;
        }
      }
      if (dro) { float e = eco[(ie + 2400 - r1) % 2400] * .2f + eco[(ie + 2400 - r2) % 2400] * .16f; eco[ie] = s + e * .55f; ie = (ie + 1) % 2400; s += e; } // piccola eco: la voce sembra uscire da un guscio
    } else if (dro) { eco[ie] = 0; ie = (ie + 1) % 2400; }
    picco = fmaxf(picco, fabsf(s)); out[i] = (int16_t)(clampf(s * cfg.vol, -1, 1) * 32000);
  }
  if (!parla) ult = -1; livOut = mix(livOut, clampf(picco * 3, 0, 1), .5f);
}

// ---------------------------------------------------------------- testa
static float forza = 1; // quanto è intensa la reazione in corso
struct Mossa { float g, i, ms; bool lenta; };
static Mossa coM[16]; static int nM = 0; static double tieniFino = 0; static float tg = 0, ti = 0, gira = 0, incl = 0, extraG = 0, extraI = 0;
static Asse aG = {0, 0, 0, {0}, 0, 0, 0}, aI = {0, 0, 0, {0}, 0, 0, 0};
static const float ALTO = K3_SU, BASSO = -K3_GIU;
static float calma = 1; // quanto è lento: 1 normale, di più quando è stanco, triste o dorme
static float durata(float gradi) { return (420 + 15 * fabsf(gradi)) * calma; } // millisecondi naturali per un movimento così lungo
static void mossa(float g, float i, float ms, bool lenta = false) { if (nM < 16) coM[nM++] = {g, i, ms, lenta}; }
static float latoDubbio = 0, base = K3_RIPOSO; // base: quanto deve alzare la testa per guardarti in faccia
// Le mosse sono spostamenti rispetto a dove sta guardando: gradi di lato, gradi in su, millisecondi prima della prossima
struct Gesto { const char *n; int q; float p[7][3]; bool lato; }; // lato: a caso verso destra o sinistra
static const Gesto GES[] = {
  {"annuisci", 4, {{0, -13, 270}, {0, 5, 270}, {0, -10, 270}, {0, 2, 260}}, false}, {"nega", 4, {{20, 0, 290}, {-19, 0, 330}, {15, 0, 300}, {-9, 0, 260}}, true},
  {"balla", 6, {{24, 8, 330}, {-24, -8, 360}, {24, 8, 360}, {-22, -8, 360}, {0, 10, 280}, {0, -9, 280}}, true}, {"indietro", 2, {{0, 15, 210}, {0, 6, 900}}, false},
  {"trema", 6, {{5, -4, 110}, {-5, -4, 110}, {5, -6, 110}, {-5, -6, 110}, {4, -4, 110}, {-4, -4, 110}}, true}, {"gira", 6, {{16, 7, 300}, {0, -9, 300}, {-16, 7, 300}, {0, 9, 300}, {12, -5, 300}, {-9, 3, 300}}, true},
  {"cerca", 3, {{-36, 3, 1300}, {36, 5, 1700}, {0, 0, 700}}, true}, {"volta", 1, {{44, -9, 2300}}, true}, {"cenno", 2, {{0, -8, 280}, {0, 3, 260}}, false}, {"sbircia", 1, {{11, 6, 1100}}, true}, {"dondola", 4, {{13, 3, 470}, {-13, 3, 520}, {12, 3, 520}, {-12, 3, 500}}, true},
  // gesti lenti: sono quelli che lo fanno sembrare vivo
  {"dubbio", 3, {{15, 8, 1700}, {12, 11, 700}, {-11, 6, 1700}}, true}, {"riflette", 2, {{17, 9, 1900}, {13, 12, 1100}}, true}, {"abbassa", 2, {{4, -12, 1700}, {0, -9, 1500}}, true}, {"ciondola", 3, {{0, -9, 1600}, {0, -1, 420}, {3, -11, 1900}}, true}, {"coccola", 3, {{7, 2, 1100}, {-6, 4, 1300}, {3, 2, 900}}, true},
  {"assopisce", 5, {{0, -8, 1900}, {0, -15, 1500}, {0, -4, 260}, {2, -12, 1700}, {0, -60, 2600}}, true}, // la testa cade, si riprende di colpo, poi cede
  {"risveglio", 4, {{0, 7, 420}, {0, -1, 600}, {-14, 3, 800}, {10, 2, 900}}, true}, {"sospiro", 2, {{0, 5, 1300}, {0, -6, 1700}}, false},
};
static const char *gestoDi(int e) { switch (e) { case CONFUSO: return "dubbio"; case SORPRESO: return "indietro"; case PENSIEROSO: return "riflette"; case TRISTE: case COMMOSSO: return "abbassa"; case ASSONNATO: return "ciondola"; case FELICE: return "cenno"; case ENTUSIASTA: case DIVERTITO: return "dondola"; case INNAMORATO: return "coccola"; case ANNOIATO: return "sospiro"; case OFFESO: return "volta"; case CURIOSO: return "sbircia"; default: return ""; } }
static void muovi(const char *m) {
  const Gesto *p = nullptr; for (const Gesto &x : GES) if (!strcmp(m, x.n)) p = &x; if (!p) return;
  bool lento = p >= GES + 11; nM = 0; tieniFino = 0; float b = clampf(tg, -70, 70), k = lento ? .8f + rnd() * .35f : clampf((.6f + rnd() * .5f) * forza, .45f, 1.3f), v = p->lato && rnd() < .5f ? -1 : 1, q = (lento ? .9f : .95f) + rnd() * .25f; int n = p->q; if (n > 3 && !lento && rnd() < .4f) n -= 2;
  if (!strcmp(m, "dubbio")) latoDubbio = v;
  if (!strcmp(m, "balla")) festaFino = now + 2600;
  for (int i = 0; i < n; i++) mossa(b + p->p[i][0] * k * v, base + p->p[i][1] * k, p->p[i][2] * q, lento && p->p[i][2] > 500);
}

// ---------------------------------------------------------------- stato
static double emoFino = 0, ultimo = 0, chiacchiera = 15000, sonnoDa = 0; static bool dorme = false, luce = false; static float umore = 0;
static char testo[200] = ""; static double testoFino = 0; static int hh = -1, mm = 0; static float ss = 0;
enum { V_OCCHI, V_AVVIO, V_TIMER, V_FINE, V_ORA, V_TESTO, V_PENSA, V_ASCOLTA, V_RADAR, V_LUCE, V_SCHEDA, V_SONNO, V_CUORE };
static int vista = V_AVVIO; static float vu = 0; static double vDa = 0, storiaT = 0; static int stile = 12;
static double timerA = 0, timerB = 0;
static char tNome[24] = "", tFine[24] = "", tSuono[48] = ""; // nome del timer, nome di quello appena finito, parole da dire alla fine
static struct { double a, b; char n[24]; } tAltri[2];      // gli altri timer in corso: si vedono come anelli interni
// finestre di tempo delle viste, e piccoli effetti
static double avvioFino = 0, fineFino = 0, occhiFino = 0, testoDa = 0, oraFino = 0, pensaFino = 0, radarFino = 0, luceFino = 0, schedaFino = 0, schedaDa = 0, cuoreFino = 0, scalaFino = 0, agganciaDa = -9999, colpoDa = -9999, oraDa = 0;
// scheda: informazioni chieste al cervello (sfizi, servizio, uscite, meteo...)
static struct { char tipo[16], tit[56], val[32], sub[72], a[56], b[56], v[400]; float p; int n, tono; } SK = {"", "", "", "", "", "", "", 0, 0, 0};
static bool guardato = false;
static bool segue = false; static double segueDa = 0; static struct { float g, i, x, y, piega; } SG = {0, 0, 0, 0, 0}; // specchio: ripete un altro motore, non decide niente
static float gx = 0, gy = 0; static double manoFino = 0; static float manoG = 0, manoA = 0;
static struct { bool c; float g, a, s, media, piega; double da, perso, vistoVicino; bool cercato, triste; } viso = {false, 0, 0, 0, 0, 0, -1, -60000, 0, true, true};
static struct { bool attivo; float g, cm; double ultimo; } rad = {false, 0, 100, 0}; // persona vista dal radar: angolo e distanza, ripuliti dai salti
static struct { float liv, fondo, prec, picco; bool voce; double da, sopra, sotto, botto; int sill; bool su; double attesa; bool vero; } mic = {0, .02f, 0, 0, false, 0, 0, 0, -9999, 0, false, 0, false};
static double occhioDaFino[2] = {0, 0}; // occhio chiuso (occhiolino, dito nell'occhio)

static void faccia(int e, float ms) {
  if (e < 0) return; if (emo != e) { char b[64]; snprintf(b, sizeof b, "{\"t\":\"faccia\",\"e\":\"%s\"}", EMO[e].id); msg(b); }
  emo = e; emoFino = ms > 0 ? now + ms : 0;
}
static void sveglia() { ultimo = now; if (dorme) { dorme = false; emo = NEUTRO; emoFino = 0; muovi("risveglio"); msg("{\"t\":\"evento\",\"n\":\"sveglio\"}"); } }
static void addormenta(bool suono) { if (dorme) return; dorme = true; sonnoDa = now; faccia(ASSONNATO, 0); muovi("assopisce"); if (suono) suona("sonno"); msg("{\"t\":\"evento\",\"n\":\"dorme\"}"); }

// ---------------------------------------------------------------- stato d'animo
// umore -1..1 (buono/cattivo), energia 0..1, affetto 0..1 (confidenza), torto: offese non ancora perdonate
static float energia = .7f, affetto = .2f, torto = 0; static double offesoDa = 0; static bool offeso = false;
K3_API float k3_stato(int i) { return i == 0 ? umore : i == 1 ? energia : i == 2 ? affetto : offeso ? 1.f : 0.f; }

// ---------------------------------------------------------------- riflessi: che cosa fa da solo, senza chiedere al Mac
// Ogni stimolo ha un repertorio di scenette. Sceglie in base allo stato d'animo e non ripete mai le ultime due.
enum { GENTILE = 1, FASTIDIO = 2 };
struct Stimolo { const char *n; float pausa, um, en, af; int tipo; };
static const Stimolo STI[] = {
  {"mano", 2500, .1f, .02f, .02f, GENTILE}, {"saluto", 3500, .2f, .06f, .04f, GENTILE}, {"pollice_su", 2500, .25f, .04f, .04f, GENTILE}, {"pollice_giu", 2500, -.3f, -.03f, -.03f, FASTIDIO},
  {"vittoria", 2500, .15f, .06f, .02f, GENTILE}, {"pugno", 2500, -.2f, .05f, -.03f, FASTIDIO}, {"indice", 2500, 0, .02f, 0, 0}, {"corna", 3500, .2f, .12f, .04f, GENTILE},
  {"sorriso", 5000, .25f, .02f, .05f, GENTILE}, {"bocca_aperta", 4500, 0, .05f, 0, 0}, {"sopracciglia", 4500, .03f, .02f, .01f, 0}, {"occhiolino", 3500, .12f, .03f, .05f, GENTILE},
  {"testa_piegata", 5000, .04f, .01f, .02f, 0}, {"vicino", 6000, -.05f, .08f, 0, 0}, {"arriva", 4000, .06f, .05f, .01f, 0}, {"bentornato", 4000, .2f, .1f, .03f, GENTILE},
  {"botto", 700, -.08f, .1f, 0, FASTIDIO}, {"buio", 5000, -.1f, -.08f, 0, 0}, {"luce", 4000, .08f, .08f, 0, 0},
  {"carezza", 1400, .25f, -.03f, .06f, GENTILE}, {"tocco", 300, 0, .02f, 0, FASTIDIO}, {"solletico", 1500, .15f, .1f, .04f, 0}, {"scossa", 4000, -.2f, .05f, -.05f, FASTIDIO},
};
static const int NS = sizeof STI / sizeof *STI; static double sUlt[NS]; static int sVolte[NS];
// condizioni: una scenetta con una condizione esce solo in quello stato, e allora è favorita
enum { PRIMA = 1, ANCORA = 2, SU = 4, GIU = 8, STANCO = 16, VIVACE = 32, AMICO = 64, OCCHIO = 128 };
struct Scena { const char *n; int e; float ms; const char *dice, *mossa; int e2; const char *dice2; int se; float peso; }; // e2: seconda parte, -1 se non c'è. "a;b" = una delle due
static const Scena SCE[] = {
  {"mano", FELICE, 3000, "ciao;ehi ciao;ciao ~2", "annuisci", -1, "", 0, 1}, {"mano", CURIOSO, 1100, "ehi;", "sbircia", FELICE, "ciao;~2", PRIMA, 1}, {"mano", FURBO, 2600, "psst;~1", "cenno", -1, "", ANCORA, 1}, {"mano", FELICE, 1800, "", "cenno", -1, "", ANCORA, 1},
  {"mano", ENTUSIASTA, 3000, "ciao wow;ciao ciao", "dondola", -1, "", VIVACE, .7f}, {"mano", ASSONNATO, 2600, "~2;sonno", "cenno", -1, "", STANCO, 1.5f}, {"mano", CONFUSO, 1200, "domanda", "sbircia", DIVERTITO, "felice;~3", ANCORA, .8f}, {"mano", TRISTE, 1500, "", "", FELICE, "ciao", GIU, 1},
  {"saluto", FELICE, 3600, "ciao ciao;ciao felice", "balla", -1, "", 0, 1}, {"saluto", ENTUSIASTA, 3600, "wow ciao;~4 ciao", "dondola", -1, "", 0, 1}, {"saluto", DIVERTITO, 3200, "~5;felice", "balla", -1, "", SU, 1}, {"saluto", SORPRESO, 900, "ehi", "", FELICE, "ciao ciao;~3", PRIMA, 1}, {"saluto", FURBO, 3000, "^4", "dondola", OCCHIO, "", ANCORA, 1}, {"saluto", INNAMORATO, 3000, "bene;ciao fusa", "dondola", -1, "", AMICO, 1},
  {"pollice_su", FELICE, 3200, "si felice;si si;fatto", "annuisci", -1, "", 0, 1}, {"pollice_su", ENTUSIASTA, 2800, "ecco wow;^3", "cenno", -1, "", SU, 1}, {"pollice_su", FURBO, 2800, "~2;si", "cenno", OCCHIO, "psst", 0, 1}, {"pollice_su", COMMOSSO, 2600, "domanda", "", FELICE, "si felice", GIU, 1.5f}, {"pollice_su", DIVERTITO, 2600, "~3 si", "dondola", -1, "", VIVACE, 1}, {"pollice_su", INNAMORATO, 3000, "bene", "", -1, "", AMICO, .8f},
  {"pollice_giu", TRISTE, 3800, "triste;~1 triste", "", -1, "", 0, 1}, {"pollice_giu", SORPRESO, 1100, "domanda", "indietro", TRISTE, "triste;uffa", PRIMA, 1}, {"pollice_giu", ARRABBIATO, 2800, "no no;~4 no", "nega", -1, "", GIU, 1}, {"pollice_giu", COMMOSSO, 3600, "~2 triste", "volta", -1, "", 0, .8f}, {"pollice_giu", CONFUSO, 2800, "boh;domanda", "sbircia", -1, "", 0, .8f}, {"pollice_giu", FURBO, 2800, "no;~3", "nega", -1, "", SU, 1},
  {"vittoria", FELICE, 3000, "wow;ecco", "", OCCHIO, "", 0, 1}, {"vittoria", ENTUSIASTA, 3200, "^4;wow felice", "balla", -1, "", 0, 1}, {"vittoria", CONFUSO, 1500, "2 domanda", "sbircia", DIVERTITO, "2 felice;~3", PRIMA, 1}, {"vittoria", FURBO, 2800, "psst ~2", "cenno", OCCHIO, "", 0, 1}, {"vittoria", DIVERTITO, 2600, "~3", "dondola", -1, "", SU, .8f},
  {"pugno", ARRABBIATO, 3000, "rabbia;no rabbia", "indietro", -1, "", 0, 1}, {"pugno", SPAVENTATO, 2800, "paura;~2 paura", "indietro", -1, "", PRIMA, 1}, {"pugno", FURBO, 2600, "~2;uffa", "cenno", -1, "", SU, 1}, {"pugno", SORPRESO, 900, "ehi", "indietro", ARRABBIATO, "rabbia", 0, 1}, {"pugno", DIVERTITO, 2600, "~3", "trema", -1, "", AMICO, 1.2f}, {"pugno", TRISTE, 3000, "domanda triste", "volta", -1, "", GIU, 1},
  {"indice", CURIOSO, 3000, "domanda;~1 domanda", "", -1, "", 0, 1}, {"indice", SORPRESO, 1300, "wow", "", CURIOSO, "domanda", 0, 1}, {"indice", CONFUSO, 2800, "boh;domanda boh", "cerca", -1, "", 0, 1}, {"indice", PENSIEROSO, 2800, "penso;~2", "", FURBO, "si", 0, .8f}, {"indice", FURBO, 2600, "uffa;~1", "nega", -1, "", ANCORA, 1},
  {"corna", ENTUSIASTA, 3800, "^5;rabbia wow", "balla", -1, "", 0, 1}, {"corna", INNAMORATO, 3400, "bene;^3 bene", "dondola", -1, "", 0, 1}, {"corna", ARRABBIATO, 1500, "rabbia rabbia", "balla", DIVERTITO, "felice;~4", 0, 1}, {"corna", DIVERTITO, 3000, "^6", "dondola", -1, "", SU, 1}, {"corna", FURBO, 2800, "^4", "cenno", OCCHIO, "", 0, .8f},
  {"sorriso", FELICE, 3400, "felice;~2;", "", -1, "", 0, 1}, {"sorriso", DIVERTITO, 2800, "~3;felice", "dondola", -1, "", SU, 1}, {"sorriso", CURIOSO, 1200, "domanda;", "sbircia", FELICE, "felice;~2", PRIMA, 1}, {"sorriso", INNAMORATO, 3200, "bene;fusa", "", -1, "", AMICO, 1}, {"sorriso", COMMOSSO, 2000, "", "", FELICE, "bene;felice", GIU, 1.4f}, {"sorriso", FURBO, 2600, "psst;", "sbircia", OCCHIO, "", 0, .7f},
  {"bocca_aperta", SORPRESO, 2400, "wow;ehi wow", "indietro", -1, "", 0, 1}, {"bocca_aperta", SORPRESO, 1100, "wow", "", DIVERTITO, "~3;felice", 0, 1}, {"bocca_aperta", ASSONNATO, 2400, "sonno", "", -1, "", STANCO, 1.6f}, {"bocca_aperta", SPAVENTATO, 2200, "paura", "cerca", -1, "", PRIMA, .7f}, {"bocca_aperta", CURIOSO, 2400, "domanda;~2 domanda", "sbircia", -1, "", 0, .8f},
  {"sopracciglia", CURIOSO, 2500, "domanda;", "", -1, "", 0, 1}, {"sopracciglia", FURBO, 2600, "~2;psst", "cenno", -1, "", 0, 1}, {"sopracciglia", SORPRESO, 1500, "ehi", "", FURBO, "~1", 0, .8f}, {"sopracciglia", CONFUSO, 2500, "boh", "sbircia", -1, "", 0, .7f},
  {"occhiolino", FELICE, 2400, "psst;~1", "", OCCHIO, "", 0, 1}, {"occhiolino", FURBO, 2800, "psst psst;", "cenno", OCCHIO, "", 0, 1}, {"occhiolino", INNAMORATO, 2800, "bene;~2", "volta", -1, "", AMICO, 1}, {"occhiolino", CONFUSO, 1300, "domanda", "sbircia", DIVERTITO, "~3", PRIMA, 1}, {"occhiolino", SORPRESO, 1000, "ehi", "", FURBO, "psst", 0, .7f},
  {"testa_piegata", CONFUSO, 2800, "boh;domanda", "", -1, "", 0, 1}, {"testa_piegata", CURIOSO, 2800, "~2 domanda;", "sbircia", -1, "", 0, 1}, {"testa_piegata", DIVERTITO, 2500, "~2", "dondola", -1, "", SU, 1}, {"testa_piegata", PENSIEROSO, 2600, "penso", "", -1, "", 0, .7f},
  {"vicino", SPAVENTATO, 2800, "paura;ehi paura", "indietro", -1, "", 0, 1}, {"vicino", SORPRESO, 1200, "ehi", "indietro", CURIOSO, "domanda;~2", 0, 1}, {"vicino", INNAMORATO, 3000, "bene;fusa", "", -1, "", AMICO, 1.4f}, {"vicino", FURBO, 2500, "~2", "sbircia", -1, "", ANCORA, 1}, {"vicino", ARRABBIATO, 2400, "no;uffa", "indietro", -1, "", GIU, 1},
  {"arriva", CURIOSO, 2000, "ehi;;domanda", "sbircia", -1, "", 0, 1}, {"arriva", FELICE, 2200, "~2;ecco", "cenno", -1, "", 0, 1}, {"arriva", FURBO, 2200, "psst;", "", -1, "", ANCORA, 1}, {"arriva", ASSONNATO, 1500, "~1", "", CURIOSO, "", STANCO, 1},
  {"bentornato", FELICE, 3800, "ciao felice;ehi ciao", "annuisci", -1, "", 0, 1}, {"bentornato", ENTUSIASTA, 3600, "wow ciao;~3 ciao", "balla", -1, "", 0, 1}, {"bentornato", SORPRESO, 900, "ehi", "", COMMOSSO, "bene;ciao", AMICO, 1}, {"bentornato", FURBO, 3000, "uffa ciao;~4", "nega", FELICE, "ciao", ANCORA, 1}, {"bentornato", CURIOSO, 1400, "domanda", "sbircia", FELICE, "ciao;ciao ~2", PRIMA, 1},
  {"botto", SORPRESO, 2200, "wow;ehi", "indietro", -1, "", 0, 1}, {"botto", SPAVENTATO, 2600, "paura;paura domanda", "trema", -1, "", 0, 1}, {"botto", SORPRESO, 900, "wow", "cerca", CONFUSO, "domanda;boh", 0, 1}, {"botto", DIVERTITO, 2300, "~3", "dondola", -1, "", ANCORA, 1}, {"botto", ARRABBIATO, 2300, "uffa;no", "nega", -1, "", GIU, 1},
  {"buio", SPAVENTATO, 3800, "paura domanda;~1 paura", "cerca", -1, "", 0, 1}, {"buio", CONFUSO, 3000, "domanda;ehi domanda", "cerca", -1, "", 0, 1}, {"buio", ASSONNATO, 3600, "sonno;~2", "", -1, "", STANCO, 1.6f}, {"buio", FURBO, 3000, "psst", "sbircia", -1, "", ANCORA, 1},
  {"luce", FELICE, 2400, "ecco;ecco ~2", "", -1, "", 0, 1}, {"luce", SORPRESO, 900, "wow", "indietro", FELICE, "ecco", 0, 1}, {"luce", ARRABBIATO, 1500, "uffa", "volta", CURIOSO, "", STANCO, 1.2f},
  {"carezza", INNAMORATO, 3200, "fusa;fusa ~1", "", -1, "", 0, 1}, {"carezza", FELICE, 3000, "fusa;bene", "dondola", -1, "", 0, 1}, {"carezza", ASSONNATO, 3400, "fusa fusa;fusa", "", -1, "", STANCO, 1.6f}, {"carezza", COMMOSSO, 3000, "~1 bene;fusa", "sbircia", -1, "", GIU, 1.4f}, {"carezza", DIVERTITO, 2600, "~3;^3", "trema", -1, "", VIVACE, .8f}, {"carezza", CURIOSO, 1100, "domanda", "", INNAMORATO, "fusa", PRIMA, 1},
  {"tocco", CURIOSO, 1700, "ehi;domanda;~1", "", -1, "", 0, 1}, {"tocco", SORPRESO, 1300, "ehi;psst", "indietro", -1, "", 0, 1}, {"tocco", DIVERTITO, 1700, "~2", "", -1, "", SU, 1}, {"tocco", ANNOIATO, 1900, "uffa;", "", -1, "", 0, .5f}, {"tocco", FURBO, 1800, "~1;", "sbircia", -1, "", 0, .8f}, {"tocco", ARRABBIATO, 1700, "no", "nega", -1, "", GIU, 1},
  {"solletico", DIVERTITO, 3000, "felice felice;~6", "trema", -1, "", 0, 1}, {"solletico", FELICE, 2800, "~4 felice;~5", "balla", -1, "", 0, 1}, {"solletico", SORPRESO, 800, "ehi", "indietro", DIVERTITO, "~5;felice", PRIMA, 1}, {"solletico", ARRABBIATO, 1200, "no no", "nega", DIVERTITO, "~4", ANCORA, .8f}, {"solletico", ENTUSIASTA, 2800, "~7", "trema", -1, "", VIVACE, .8f},
  {"scossa", STORDITO, 4000, "giro;giro ~2", "gira", -1, "", 0, 1}, {"scossa", STORDITO, 2600, "giro", "gira", ARRABBIATO, "rabbia;no no", 0, 1}, {"scossa", STORDITO, 2400, "giro", "trema", DIVERTITO, "~3", SU, 1}, {"scossa", SPAVENTATO, 1500, "pericolo", "trema", STORDITO, "giro", PRIMA, 1},
  // situazioni speciali
  {"_stufo", ANNOIATO, 2600, "uffa;~1;", "volta", -1, "", 0, 1}, {"_stufo", PENSIEROSO, 2200, ";penso", "", -1, "", 0, .8f}, {"_stufo", FURBO, 2200, "~2;uffa", "sbircia", -1, "", 0, .8f}, {"_stufo", ANNOIATO, 2000, "", "cenno", -1, "", 0, .8f},
  {"_fastidio", ARRABBIATO, 2600, "no rabbia;rabbia;~3 no", "nega", -1, "", 0, 1}, {"_fastidio", OFFESO, 3000, "uffa;no", "volta", -1, "", 0, 1}, {"_fastidio", ARRABBIATO, 1500, "no no", "trema", ANNOIATO, "uffa", 0, .8f},
  {"_offeso", OFFESO, 3600, "uffa;no;", "volta", -1, "", 0, 1}, {"_offeso", OFFESO, 3000, ";~1", "", -1, "", 0, 1}, {"_offeso", FURBO, 1500, "", "sbircia", OFFESO, "no;uffa", 0, 1}, {"_offeso", TRISTE, 3000, "triste;~2", "volta", -1, "", 0, .7f},
  {"_pace", COMMOSSO, 1900, "domanda", "sbircia", INNAMORATO, "bene;fusa", 0, 1}, {"_pace", OFFESO, 1100, "uffa", "", FELICE, "si felice;bene", 0, 1}, {"_pace", COMMOSSO, 2200, "~2", "", FELICE, "ciao bene", 0, 1},
  {"_sollievo", SORPRESO, 900, "domanda", "", ENTUSIASTA, "si wow;si felice", 0, 1}, {"_sollievo", COMMOSSO, 1500, "~1", "", FELICE, "si si;felice", 0, 1},
  {"_brusco", SORPRESO, 1100, "wow domanda", "cerca", ARRABBIATO, "uffa;rabbia", 0, 1}, {"_brusco", SPAVENTATO, 2600, "paura", "cerca", -1, "", 0, 1}, {"_brusco", CONFUSO, 2600, "~2 domanda", "cerca", -1, "", 0, 1},
  {"_risposta", FELICE, 2200, "", "annuisci", -1, "", 0, 1}, {"_risposta", CURIOSO, 2400, "", "sbircia", -1, "", 0, 1}, {"_risposta", FURBO, 2200, "", "cenno", -1, "", 0, .8f}, {"_risposta", PENSIEROSO, 2400, "", "", -1, "", 0, .7f}, {"_risposta", DIVERTITO, 2200, "", "dondola", -1, "", SU, 1}, {"_risposta", ANNOIATO, 2400, "", "", -1, "", STANCO, 1}, {"_risposta", TRISTE, 2400, "", "", -1, "", GIU, 1},
  {"_noia", CURIOSO, 2600, "domanda;~2;", "cerca", -1, "", 0, 1}, {"_noia", FURBO, 3200, "^5;^7", "dondola", -1, "", 0, 1}, {"_noia", ASSONNATO, 2400, "sonno", "", CURIOSO, "", STANCO, 2}, {"_noia", PENSIEROSO, 2800, "penso;", "", -1, "", 0, 1}, {"_noia", ANNOIATO, 3000, "uffa;", "volta", -1, "", 0, .8f}, {"_noia", ENTUSIASTA, 2600, "^4;ecco", "balla", -1, "", VIVACE, 1}, {"_noia", FELICE, 2400, "^3;felice", "", -1, "", SU, 1}, {"_noia", INNAMORATO, 2400, "~1;", "sbircia", -1, "", AMICO, .7f}, {"_noia", TRISTE, 2600, "~1 triste;uffa", "", -1, "", GIU, 1},
};
static const int NC = sizeof SCE / sizeof *SCE; static int recenti[12] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}, nRec = 0;
static struct { int e; float ms; char dice[48]; double quando; bool occhio; } poi = {0, 0, "", 0, false}; static char daDire[48] = ""; static double direA = 0;
static void unaDi(const char *a, char *o, size_t n) { // "a;b;c" -> una a caso
  int c = 1; for (const char *p = a; *p; p++) if (*p == ';') c++; int k = (int)(rnd() * c); while (k) if (*a++ == ';') k--; size_t i = 0; while (*a && *a != ';' && i + 1 < n) o[i++] = *a++; o[i] = 0;
}
static bool scena(const char *n, int volte) {
  float P[NC], tot = 0; int scelta = -1, ultime = 0;
  for (int giro2 = 0; giro2 < 2 && tot <= 0; giro2++) for (int i = 0; i < NC; i++) {
    const Scena &c = SCE[i]; P[i] = 0; if (strcmp(c.n, n)) continue; int se = c.se;
    if ((se & PRIMA && volte) || (se & ANCORA && !volte) || (se & SU && umore < .2f) || (se & GIU && umore > -.15f) || (se & STANCO && energia > .35f) || (se & VIVACE && energia < .6f) || (se & AMICO && affetto < .4f)) continue;
    float w = c.peso * (se ? 1.6f : 1);
    if (umore < -.3f && (c.e == ENTUSIASTA || c.e == DIVERTITO)) w *= .3f; if (energia < .3f && c.e == ENTUSIASTA) w *= .2f; if (cfg.fifone && c.e == SPAVENTATO) w *= 3; if (cfg.brontolone && (c.e == ARRABBIATO || c.e == ANNOIATO)) w *= 2.5f; if (cfg.affettuoso && (c.e == INNAMORATO || c.e == FELICE)) w *= 2;
    ultime = 0; for (int k = 0; k < 12 && !giro2; k++) if (int q = recenti[(nRec + 11 - k) % 12]; q >= 0 && !strcmp(SCE[q].n, n) && ultime++ < 2 && q == i) w = 0;
    if (nRec && recenti[(nRec + 11) % 12] >= 0 && SCE[recenti[(nRec + 11) % 12]].e == c.e) w *= .5f; // evita anche due facce uguali di fila
    P[i] = w; tot += w;
  }
  if (tot <= 0) return false; float x = rnd() * tot; for (int i = 0; i < NC; i++) if (P[i] > 0) { scelta = i; if ((x -= P[i]) <= 0) break; }
  const Scena &c = SCE[scelta]; recenti[nRec] = scelta; nRec = (nRec + 1) % 12;
  // prima volta più intensa, poi via via più contenuta; stanco = lento e piccolo
  forza = clampf((1.2f - volte * .12f) * (.7f + energia * .5f) * (.85f + rnd() * .3f), .5f, 1.35f); float ms = c.ms * (.8f + rnd() * .5f);
  faccia(c.e, ms + (c.e2 >= 0 && c.e2 < NEMO ? 200 : 0)); muovi(*c.mossa ? c.mossa : rnd() < .7f ? gestoDi(c.e) : ""); unaDi(c.dice, daDire, sizeof daDire); direA = now + 40 + rnd() * (220 + 320 * (1 - energia));
  poi.quando = 0; if (c.e2 >= 0) { poi.occhio = c.e2 == OCCHIO; poi.e = c.e2; poi.ms = 1800 + rnd() * 1600; poi.quando = now + (poi.occhio ? 350 + rnd() * 700 : ms); unaDi(c.dice2, poi.dice, sizeof poi.dice); }
  return true;
}
static void scenaAvanti() {
  if (direA && now >= direA && !(parla && fraseLen - vt > 250)) { direA = 0; if (*daDire) suona(daDire); }
  if (poi.quando && now >= poi.quando) { poi.quando = 0; if (poi.occhio) occhioDaFino[rnd() < .5f] = now + 380 + rnd() * 350; else faccia(poi.e, poi.ms); if (*poi.dice) { strcpy(daDire, poi.dice); direA = now + 60; } }
}
static void scenaFerma() { direA = 0; poi.quando = 0; forza = 1; }
static char ultimoSti[16] = ""; static double ultimoStiT = -99999;
void k3_stimolo(const char *n) { if (segue) return;
  for (int i = 0; i < NS; i++) if (!strcmp(n, STI[i].n)) {
    const Stimolo &r = STI[i]; ultimo = now; if (sUlt[i] > 0 && now - sUlt[i] < r.pausa) return;
    bool dormiva = dorme; sveglia(); sVolte[i] = sUlt[i] > 0 && now - sUlt[i] < 45000 ? sVolte[i] + 1 : 0; sUlt[i] = now; int v = sVolte[i];
    char b[80]; snprintf(b, sizeof b, "{\"t\":\"stimolo\",\"n\":\"%s\"}", n); msg(b); chiacchiera = now + 9000 + rnd() * 9000; extraI = 0;
    // effetto sullo stato d'animo: ripetere conta sempre meno
    float k = 1.f / (1 + v * .5f); umore = clampf(umore + r.um * k, -1, 1); energia = clampf(energia + r.en * k, 0, 1); affetto = clampf(affetto + r.af * k, 0, 1);
    if (r.tipo == FASTIDIO) torto += !strcmp(n, "tocco") || !strcmp(n, "botto") ? (v >= 3 ? .5f : .1f) : .6f; else if (r.tipo == GENTILE) torto = fmaxf(0, torto - (offeso ? .45f : .3f));
    bool sollievo = !strcmp(n, "pollice_su") && !strcmp(ultimoSti, "pollice_giu") && now - ultimoStiT < 15000; snprintf(ultimoSti, sizeof ultimoSti, "%s", n); ultimoStiT = now;
    occhiFino = now + 2600; radarFino = oraFino = luceFino = 0; agganciaDa = now; if (!strcmp(n, "botto") || !strcmp(n, "scossa")) colpoDa = now; const char *quale = n;
    if (dormiva && r.tipo == FASTIDIO) quale = "_brusco";
    else if (offeso && r.tipo == GENTILE) { if (torto <= 0) { offeso = false; quale = "_pace"; msg("{\"t\":\"evento\",\"n\":\"pace\"}"); } else quale = "_offeso"; }
    else if (!offeso && torto >= 1.7f && r.tipo == FASTIDIO) { offeso = true; offesoDa = now; torto = 1.3f; quale = "_offeso"; msg("{\"t\":\"evento\",\"n\":\"offeso\"}"); }
    else if (sollievo) quale = "_sollievo";
    else if (r.tipo == FASTIDIO && v >= 3 && rnd() < .7f) quale = "_fastidio";
    else if (r.tipo != FASTIDIO && v >= 3 && rnd() < .3f + .1f * v) quale = "_stufo";
    scena(quale, v); if (!strcmp(n, "indice")) extraI = 14;
    return;
  }
}

// ---------------------------------------------------------------- sensi
void k3_ora(int h, int m, int s) { hh = h; mm = m; ss = (float)s; oraDa = now; }
void k3_voce_da(float g) { if (segue) return; sveglia(); nM = 0; tieniFino = 0; mossa(clampf(g, -90, 90), base + 3, 5000); faccia(CURIOSO, 3500); }
void k3_mano(float g, float a) { if (segue) return; manoG = g; manoA = a; manoFino = now + 500; ultimo = now; }
void k3_viso(int c, float g, float a, float s, float piega) { if (segue) return;
  if (c) {
    ultimo = now; double via = now - viso.perso;
    if (!viso.c) { viso.c = true; viso.da = now; viso.media = s; viso.vistoVicino = 0; viso.cercato = viso.triste = false; k3_stimolo(via > 20000 ? "bentornato" : via > 2500 ? "arriva" : ""); }
    viso.g = g; viso.a = a; viso.s = s; viso.piega = mix(viso.piega, piega, .3f);
    if (s > viso.media * 1.4f && now - viso.da > 1500) { if (!viso.vistoVicino) viso.vistoVicino = now; else if (now - viso.vistoVicino > 250) k3_stimolo("vicino"); } else viso.vistoVicino = 0;
    viso.media = mix(viso.media, s, s > viso.media ? .012f : .05f);
  } else if (viso.c) { viso.c = false; viso.perso = now; }
}
// Il radar dà direzione e distanza, non l'altezza: quanto alzare la testa si ricava dalla distanza e dall'altezza degli occhi (config "occhi", cm sopra il piano).
// Chi sta fermo sparisce spesso dal radar: prima di dire che è andato via si aspetta.
void k3_radar(int c, float g, float cm) {
  if (c && cm > 5) {
    bool nuovo = !viso.c || !rad.attivo; rad.attivo = true; rad.ultimo = now; rad.g = nuovo ? g : mix(rad.g, g, .35f); rad.cm = nuovo ? cm : mix(rad.cm, cm, .3f);
    float h = cfg.occhi + 43 * clampf((rad.cm - 130) / 90, 0, 1), a = clampf(atan2f(h - 16, rad.cm) * 57.29578f, 0, ALTO); // lontano di solito si sta in piedi
    k3_viso(1, clampf(rad.g, -90, 90), a, clampf(40 / rad.cm, .05f, 1), 0);
  } else if (rad.attivo && now - rad.ultimo > 20000) { rad.attivo = false; k3_viso(0, 0, 0, 0, 0); }
}
void k3_mic(float l) { if (segue) return;
  // ascolta: distingue un botto da una voce, segue il ritmo delle sillabe
  if (orecchie) { mic.vero = true; mic.voce = true; mic.prec = l; mic.liv = mix(mic.liv, l, l > mic.liv ? .6f : .25f); mic.sotto = 0; return; } // sta ascoltando te: segue il volume e basta, anche nelle pause
  mic.vero = true; double zitto = now - fineParla; if (parla || zitto < 350) { mic.voce = false; mic.sopra = 0; mic.prec = l; return; }
  float salto = l - mic.prec; mic.prec = l; mic.liv = mix(mic.liv, l, l > mic.liv ? .6f : .25f);
  mic.fondo = mix(mic.fondo, l, l < mic.fondo ? .1f : .002f); float soglia = mic.fondo * 1.8f + .05f;
  if (salto > .38f && l > .6f && !mic.voce && now - mic.botto > 600) { mic.botto = now; mic.sopra = 0; k3_stimolo("botto"); return; }
  bool su = l > soglia; if (su && !mic.su) mic.sill++; mic.su = su;
  if (su) { mic.sotto = 0; if (!mic.sopra) { mic.sopra = now; mic.sill = 1; } if (!mic.voce && now - mic.sopra > 280) { mic.voce = true; mic.da = mic.sopra; sveglia(); occhiFino = 0; faccia(CURIOSO, 0); extraG = rnd() < .5f ? -6 : 6; msg("{\"t\":\"evento\",\"n\":\"voce\"}"); } }
  else { if (!mic.sotto) mic.sotto = now; if (!mic.voce && now - mic.sotto > 200) mic.sopra = 0; if (mic.voce && now - mic.sotto > 750) { mic.voce = false; mic.sopra = 0; mic.attesa = now + 250; extraG = 0; msg("{\"t\":\"evento\",\"n\":\"voce_finita\"}"); } }
}
static struct { bool giu; float x, y, corsa, tot; double da; int volte; double primo; float dx; int inv; } dito = {false, 0, 0, 0, 0, 0, 0, 0, 0, 0};
void k3_tocco(int f, float x, float y) {
  x *= 1.5f; y *= 1.5f; // le soglie sono nate su 480x256
  if (f == 0) { dito.giu = true; dito.x = x; dito.y = y; dito.corsa = dito.tot = 0; dito.da = now; dito.inv = 0; dito.dx = 0; sveglia(); }
  else if (f == 1 && dito.giu) {
    float dx = x - dito.x, d = lun(dx, y - dito.y); dito.corsa += d; dito.x = x; dito.y = y; if (dx * dito.dx < 0) dito.inv++; if (dx) dito.dx = dx;
    if (dito.inv > 5 && now - dito.da < 1500) { dito.inv = 0; dito.da = now; dito.corsa = 0; k3_stimolo("solletico"); } else if (dito.corsa > 260) { dito.corsa = 0; dito.tot += 1; k3_stimolo("carezza"); }
  } else if (f == 2 && dito.giu) {
    dito.giu = false; if (dito.corsa < 40 && dito.tot < 1 && now - dito.da < 700) { int o = x > 240; if (fabsf(x - (o ? 322 : 158)) < 66 && y > 50 && y < 200) occhioDaFino[o] = now + 420; k3_stimolo("tocco"); }
  }
}

// ---------------------------------------------------------------- comandi JSON (oggetti piatti, più una lista "frase")
static const char *campo(const char *j, const char *k) {
  int liv = 0; bool chiave = false; size_t n = strlen(k);
  for (const char *p = j; *p; p++) {
    if (*p == '"') { const char *a = ++p; while (*p && *p != '"') { if (*p == '\\' && p[1]) p++; p++; } if (!*p) return nullptr; if (chiave && liv == 1 && (size_t)(p - a) == n && !strncmp(a, k, n)) { const char *q = p + 1; while (*q == ' ') q++; if (*q == ':') { q++; while (*q == ' ') q++; return q; } } chiave = false; }
    else if (*p == '{' || *p == '[') { liv++; chiave = *p == '{'; } else if (*p == '}' || *p == ']') liv--; else if (*p == ',') chiave = liv == 1;
  }
  return nullptr;
}
static bool str(const char *j, const char *k, char *o, size_t n) {
  o[0] = 0; const char *p = campo(j, k); if (!p || *p != '"') return false; size_t i = 0;
  for (p++; *p && *p != '"' && i + 4 < n; p++) {
    if (*p != '\\') { o[i++] = *p; continue; }
    p++; if (*p == 'n') o[i++] = ' '; else if (*p == 'u' && strlen(p) > 4) { char h[5] = {p[1], p[2], p[3], p[4], 0}; int c = (int)strtol(h, nullptr, 16); p += 4; if (c < 128) o[i++] = (char)c; else if (c < 2048) { o[i++] = (char)(192 | c >> 6); o[i++] = (char)(128 | (c & 63)); } else { o[i++] = (char)(224 | c >> 12); o[i++] = (char)(128 | (c >> 6 & 63)); o[i++] = (char)(128 | (c & 63)); } } else o[i++] = *p;
  }
  o[i] = 0; return true;
}
static float numr(const char *j, const char *k, float d) { const char *p = campo(j, k); if (!p) return d; if (*p == 't') return 1; if (*p == 'f') return 0; char *e; float v = strtof(p, &e); return e == p || !isfinite(v) ? d : v; }
void k3_cmd(const char *j) {
  char t[16], s[200]; if (!str(j, "t", t, sizeof t)) return; mic.attesa = 0; if (!strcmp(t, "faccia") || !strcmp(t, "suono") || !strcmp(t, "ferma") || !strcmp(t, "dormi")) scenaFerma();
  if (!strcmp(t, "faccia")) { sveglia(); str(j, "e", s, sizeof s); faccia(emoId(s), numr(j, "ms", 6000)); if (!nM && now >= tieniFino && emo != NEUTRO) muovi(gestoDi(emo)); if (timerB && now - timerA > 1500) occhiFino = now + 2600; }
  else if (!strcmp(t, "schermo")) { sveglia(); str(j, "testo", testo, sizeof testo); testoDa = now + (emo == NEUTRO ? 0 : 900); cuoreFino = 0; testoFino = *testo ? testoDa + clampf(numr(j, "ms", 5000), 500, 60000) : 0; occhiFino = 0; }
  else if (!strcmp(t, "cuore")) { sveglia(); testo[0] = 0; str(j, "testo", testo, sizeof testo); testoFino = schedaFino = pensaFino = occhiFino = 0; cuoreFino = now + clampf(numr(j, "ms", 7000), 1000, 60000); } // un cuore grande con una frase sotto
  else if (!strcmp(t, "suono")) {
    const char *p = campo(j, "frase"); if (!p || *p != '[') return; size_t i = 0;
    for (p++; *p && *p != ']' && i + 1 < sizeof s; p++) if (*p == ',') s[i++] = ' '; else if (*p != '"' && *p != ' ') s[i++] = *p;
    s[i] = 0; if (str(j, "emozione", t, sizeof t) && emoId(t) >= 0) faccia(emoId(t), 6000); suona(s);
  }
  else if (!strcmp(t, "chiamato")) { sveglia(); scenaFerma(); if (viso.c) { nM = 0; tieniFino = 0; mossa(viso.g, viso.a, 4000); } else muovi("cerca"); faccia(CURIOSO, 3500); } // l'hanno chiamato: si gira verso chi c'è, o lo cerca
  else if (!strcmp(t, "testa")) { sveglia(); if (str(j, "mossa", s, sizeof s)) muovi(s); else { nM = 0; tieniFino = 0; mossa(clampf(numr(j, "gira", 0), -90, 90), clampf(numr(j, "inclina", 0), BASSO, ALTO), numr(j, "ms", 5000)); scalaFino = now + 2400; } }
  else if (!strcmp(t, "luce")) { sveglia(); luce = numr(j, "on", 0) > 0; luceFino = now + 2300; occhiFino = 0; }
  else if (!strcmp(t, "timer")) { float sec = clampf(numr(j, "sec", 0), 0, 86400); timerA = now - fmaxf(0, numr(j, "tot", sec) - sec) * 1000.; timerB = sec > 0 ? now + sec * 1000. : 0; sveglia(); occhiFino = 0;
    str(j, "nome", tNome, sizeof tNome); str(j, "suono", tSuono, sizeof tSuono); static const char *K[2][3] = {{"s1", "t1", "n1"}, {"s2", "t2", "n2"}};
    for (int i = 0; i < 2; i++) { float r = clampf(numr(j, K[i][0], 0), 0, 86400); tAltri[i].b = r > 0 ? now + r * 1000. : 0; tAltri[i].a = now - fmaxf(0, numr(j, K[i][1], r) - r) * 1000.; str(j, K[i][2], tAltri[i].n, sizeof tAltri[i].n); } }
  else if (!strcmp(t, "scheda")) { sveglia(); str(j, "tipo", SK.tipo, sizeof SK.tipo); str(j, "tit", SK.tit, sizeof SK.tit); str(j, "val", SK.val, sizeof SK.val); str(j, "sub", SK.sub, sizeof SK.sub); str(j, "a", SK.a, sizeof SK.a); str(j, "b", SK.b, sizeof SK.b); str(j, "v", SK.v, sizeof SK.v);
    SK.p = clampf(numr(j, "p", 0), 0, 1); SK.n = (int)clampf(numr(j, "n", 0), -9999, 9999); str(j, "tono", s, sizeof s); SK.tono = !strcmp(s, "male") ? 2 : !strcmp(s, "attento") ? 1 : 0; schedaDa = now + (emo == NEUTRO ? 0 : 900); schedaFino = *SK.tipo ? schedaDa + clampf(numr(j, "ms", 11000), 1000, 60000) : 0; occhiFino = testoFino = pensaFino = 0; }
  else if (!strcmp(t, "guardato")) guardato = numr(j, "on", 0) > 0; // qualcuno guarda dalla telecamera: lo schermo lo dice sempre
  else if (!strcmp(t, "ora")) { sveglia(); oraFino = now + numr(j, "ms", 6000); occhiFino = 0; }
  else if (!strcmp(t, "pensa")) { sveglia(); bool su = numr(j, "on", 1) > 0; pensaFino = su ? now + 40000 : 0; occhiFino = 0; if (su) faccia(PENSIEROSO, 40000); }
  else if (!strcmp(t, "radar")) { sveglia(); radarFino = now + numr(j, "ms", 6000); occhiFino = 0; }
  else if (!strcmp(t, "avvio")) { sveglia(); faccia(NEUTRO, 0); vista = V_AVVIO; vu = 1; vDa = now; avvioFino = now + 2700; suona("acceso ciao"); }
  else if (!strcmp(t, "ferma")) { nM = 0; tieniFino = 0; parla = false; testoFino = oraFino = pensaFino = radarFino = luceFino = schedaFino = cuoreFino = SO.fine = 0; }
  else if (!strcmp(t, "dormi")) addormenta(numr(j, "suono", 0) > 0);
  else if (!strcmp(t, "ascolta")) { bool su = numr(j, "on", 0) > 0; orecchie = su; mic.sopra = 0; scenaFerma(); if (su) { sveglia(); parla = false; orecchieFino = now + 40000; mic.voce = true; mic.vero = false; occhiFino = 0; testoFino = schedaFino = oraFino = radarFino = luceFino = cuoreFino = SO.fine = 0; faccia(CURIOSO, 0); } else { mic.voce = false; emoFino = now + 1; chiacchiera = fmax(chiacchiera, now + 8000); } mic.liv = su ? .5f : 0; }
  else if (!strcmp(t, "animo")) { // tono delle parole sentite: v da -1 (cattivo) a 1 (gentile). Se è offeso, o fa pace, risponde lui
    float v = clampf(numr(j, "v", 0), -1, 1); bool era = offeso; umore = clampf(umore + v * .25f, -1, 1); affetto = clampf(affetto + v * .05f, 0, 1); ultimo = now;
    if (v > 0) torto = fmaxf(0, torto - v * (era ? .6f : .4f)); else torto -= v * .7f;
    if (!offeso && torto >= 1.7f) { offeso = true; offesoDa = now; torto = 1.3f; msg("{\"t\":\"evento\",\"n\":\"offeso\"}"); }
    if (offeso && torto <= 0) { offeso = false; msg("{\"t\":\"evento\",\"n\":\"pace\"}"); scena("_pace", 0); } else if (offeso) scena("_offeso", 0);
  }
  else if (!strcmp(t, "ricorda")) { umore = clampf(numr(j, "umore", umore), -1, 1); energia = clampf(numr(j, "energia", energia), .05f, 1); affetto = clampf(numr(j, "affetto", affetto), .1f, 1); } // stato d'animo salvato dall'ultima volta
  else if (!strcmp(t, "stimolo")) { str(j, "n", s, sizeof s); k3_stimolo(s); }
  else if (!strcmp(t, "parola")) { char id[16]; if (!str(j, "id", id, sizeof id) || !str(j, "c", s, sizeof s)) return; int i = parId(id); if (i < 0) { if (nPar >= 112) return; i = nPar++; strcpy(PAR[i].id, id); PAR[i].n[0] = 0; } strcpy(PAR[i].c, s); str(j, "n", PAR[i].n, sizeof PAR[i].n); }
  else if (!strcmp(t, "config")) {
    if (str(j, "timbro", s, sizeof s)) cfg.timbro = !strcmp(s, "puro") ? PURO : !strcmp(s, "ruvido") ? RUVIDO : !strcmp(s, "fischio") ? FISCHIO : !strcmp(s, "metallico") ? METALLICO : DROIDE;
    if (str(j, "stile", s, sizeof s)) { static const char *S[] = {"fessure", "ottiche", "visore", "nucleo", "matrice", "prima", "nebulosa", "iride", "buconero", "campo", "onda", "sfera", "plancia"}; for (int i = 0; i < 13; i++) if (!strcmp(s, S[i])) stile = i; }
    if (str(j, "colore", s, sizeof s) && *s == '#') cfg.col = (uint32_t)strtoul(s + 1, nullptr, 16);
    if (str(j, "toni", s, sizeof s)) { tono = *s == '#' && strlen(s) >= 15 && s[8] == '#'; if (tono) { tonP = (uint32_t)strtoul(s + 1, nullptr, 16) & 0xffffff; tonA = (uint32_t)strtoul(s + 9, nullptr, 16) & 0xffffff; } } // "#profondo #acceso", oppure "" per i colori di serie
    if (str(j, "indole", s, sizeof s)) { cfg.fifone = !strcmp(s, "fifone"); cfg.brontolone = !strcmp(s, "brontolone"); cfg.affettuoso = !strcmp(s, "affettuoso"); }
    cfg.tono = clampf(numr(j, "tono", cfg.tono), -12, 12); cfg.vel = clampf(numr(j, "vel", cfg.vel * 100), 60, 160) / 100; cfg.vol = clampf(numr(j, "vol", cfg.vol * 100), 0, 100) / 100; cfg.chiac = clampf(numr(j, "chiac", cfg.chiac), 0, 10); cfg.sonno = clampf(numr(j, "sonno", cfg.sonno), 1, 30); cfg.occhi = clampf(numr(j, "occhi", cfg.occhi), 20, 90); cfg.vita = clampf(numr(j, "vita", cfg.vita), 0, 10); cfg.sott = numr(j, "sott", cfg.sott) > 0; cfg.led = clampf(numr(j, "led", cfg.led), 0, 10);
  }
}

// ---------------------------------------------------------------- pensa
static double sguardoA = 0, batteA = 2500; static float batte = 0;
static struct { float o, t, k, b, a, x, y, i, piega, r, g, bl; int forma; } F = {0, 0, 0, 0, 0, 0, 0, 0, 0, 217, 198, 90, 0};

// ---------------------------------------------------------------- disegna
// Tutto è in unità dello schermo vero (320x170). Z ingrandisce solo nel simulatore: le forme sono matematiche, restano nitide.
#ifdef __wasm__
enum { ZMAX = 3 }; static int Z = 2;
#else
enum { ZMAX = 1 }; static const int Z = 1;
#endif
static uint8_t fb[K3_W * K3_H * ZMAX * ZMAX]; uint8_t *k3_fb(void) { return fb; }
static LENTA uint8_t fb2[K3_W * K3_H * ZMAX * ZMAX]; uint8_t *k3_fb2(void) { return fb2; } // secondo colore, solo per lo stile nebulosa
static const float PI2 = 6.2831853f; static float velo = 1, TT = 0; // velo: opacità generale, TT: secondi
static struct { float nx, ny, c; } TG[2]; static int nTG = 0;       // tagli: palpebre meccaniche
static float liscio(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
static float caso(int i) { uint32_t h = (uint32_t)i * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (h & 0xffff) / 65536.f; }
static float onda(float x) { int i = (int)floorf(x); float f = x - i; return mix(caso(i), caso(i + 1), f * f * (3 - 2 * f)); }
static uint8_t *piano = fb; static inline void accendi(int x, int y, float a) { uint8_t &p = piano[y * K3_W * Z + x]; p = (uint8_t)(p + clampf(a, 0, 1) * (255 - p)); }
// disegna una forma data la sua distanza: bordo netto più alone
// S: la distanza è vera (non cambia più di un pixel ogni pixel), quindi lontano dalla forma si salta. Sulla scheda vale da tre a cinque volte la velocità
template <bool S = false, class D> static void forma(float x0, float y0, float x1, float y1, float v, float al, D dist) {
  v *= velo; if (v < .01f) return; int a0 = (int)fmaxf(0, floorf((x0 - al) * Z)), a1 = (int)fminf(K3_W * Z - 1, ceilf((x1 + al) * Z)), b0 = (int)fmaxf(0, floorf((y0 - al) * Z)), b1 = (int)fminf(K3_H * Z - 1, ceilf((y1 + al) * Z)); float iz = 1.f / Z, ia = al > 0 ? 1 / al : 0;
  for (int y = b0; y <= b1; y++) { float Y = (y + .5f) * iz; for (int x = a0; x <= a1; x++) {
    float X = (x + .5f) * iz, d = dist(X, Y); if (d >= al + .5f) { if (S) { float k = (d - al - .5f) * Z - .01f; if (k > 1) x += k > 4096 ? 4096 : (int)k; } continue; } float t = 1; for (int k = 0; k < nTG; k++) t = fminf(t, clampf((TG[k].c - TG[k].nx * X - TG[k].ny * Y) * Z + .5f, 0, 1)); if (t <= 0) continue;
    float c = clampf(.5f - d * Z, 0, 1), g = d < al && ia > 0 ? 1 - fmaxf(d, 0) * ia : 0; accendi(x, y, v * t * (c + (1 - c) * g * g * .32f));
  } }
}
static void linea(float x0, float y0, float x1, float y1, float w, float v, float al = 0) {
  float dx = x1 - x0, dy = y1 - y0, L = dx * dx + dy * dy + 1e-6f, h = w / 2;
  forma<true>(fminf(x0, x1) - h, fminf(y0, y1) - h, fmaxf(x0, x1) + h, fmaxf(y0, y1) + h, v, al, [=](float X, float Y) { float px = X - x0, py = Y - y0, t = clampf((px * dx + py * dy) / L, 0, 1); return lun(px - t * dx, py - t * dy) - h; });
}
static void disco(float cx, float cy, float r, float v, float al = 0) { forma<true>(cx - r, cy - r, cx + r, cy + r, v, al, [=](float X, float Y) { return lun(X - cx, Y - cy) - r; }); }
static void arco(float cx, float cy, float R, float w, float a0, float a1, float v, float al = 0) { // angoli in radianti, 0 a destra, orario
  float h = w / 2, m = (a0 + a1) / 2, s = (a1 - a0) / 2, RM = R + h + al + 1, Rm = fmaxf(0, R - h - al - 1); if (s <= 0) return; bool tutto = s >= 3.1415f; float ex0 = cx + R * cosf(a0), ey0 = cy + R * sinf(a0), ex1 = cx + R * cosf(a1), ey1 = cy + R * sinf(a1); RM *= RM; Rm *= Rm;
  float bx0 = fminf(ex0, ex1), bx1 = fmaxf(ex0, ex1), by0 = fminf(ey0, ey1), by1 = fmaxf(ey0, ey1); auto in = [&](float a) { float d = a - m; d -= PI2 * floorf(d / PI2 + .5f); return tutto || fabsf(d) <= s; }; // solo il riquadro che serve
  if (in(0)) bx1 = cx + R; if (in(PI2 / 2)) bx0 = cx - R; if (in(PI2 / 4)) by1 = cy + R; if (in(-PI2 / 4)) by0 = cy - R;
  forma<true>(bx0 - h, by0 - h, bx1 + h, by1 + h, v, al, [=](float X, float Y) { float dx = X - cx, dy = Y - cy, q = dx * dx + dy * dy; float dr = fabsf(sqrtf(q) - R) - h; if (q > RM || q < Rm) return dr; if (tutto) return dr; float a = atan2f(dy, dx) - m; a -= PI2 * floorf(a / PI2 + .5f); if (fabsf(a) <= s) return dr; return fminf(lun(X - ex0, Y - ey0), lun(X - ex1, Y - ey1)) - h; });
}
static void barra(float cx, float cy, float w, float h, float r, float v, float al = 0, float cs = 1, float sn = 0) { // rettangolo smussato, anche ruotato
  float hx = w / 2, hy = h / 2, bx = hx * fabsf(cs) + hy * fabsf(sn), by = hy * fabsf(cs) + hx * fabsf(sn);
  forma<true>(cx - bx, cy - by, cx + bx, cy + by, v, al, [=](float X, float Y) { float dx = X - cx, dy = Y - cy, qx = fabsf(dx * cs + dy * sn) - hx + r, qy = fabsf(dy * cs - dx * sn) - hy + r; return (qx > 0 && qy > 0 ? lun(qx, qy) : fmaxf(qx, qy)) - r; });
}
static void raggio(float cx, float cy, float r0, float r1, float a, float w, float v, float al = 0) { float c = cosf(a), s = sinf(a); linea(cx + c * r0, cy + s * r0, cx + c * r1, cy + s * r1, w, v, al); }
static void angolari(float x0, float y0, float x1, float y1, float l, float w, float v) {
  for (int i = 0; i < 4; i++) { float x = i & 1 ? x1 : x0, y = i & 2 ? y1 : y0, dx = i & 1 ? -l : l, dy = i & 2 ? -l : l; linea(x, y, x + dx, y, w, v); linea(x, y, x, y + dy, w, v); }
}
// ---- testo
static const char *utf(const char *p, int *c) { unsigned char u = (unsigned char)*p; if (u < 128) { *c = u; return p + 1; } int n = u >= 0xF0 ? 3 : u >= 0xE0 ? 2 : 1; int v = u & (0x3F >> n); p++; while (n-- && (*p & 0xC0) == 0x80) v = v << 6 | (*p++ & 63); *c = v; return p; }
static const Glifo *glifo(int c) { if (c == 0x2018 || c == 0x2BC || c == '\'') c = 0x2019; for (int i = 0; i < F_N; i++) if (FG[i].c == c) return &FG[i]; return nullptr; }
static float passo(int c, float sz) { if (c >= '0' && c <= '9') c = '0'; const Glifo *g = c == ' ' ? nullptr : glifo(c); return (g ? g->p / 8.f : F_EM * .28f) * sz / F_EM; }
static float larg(const char *s, const char *fine, float sz) { float w = 0; int c; while (*s && s != fine) { s = utf(s, &c); w += passo(c, sz); } return w; }
static void lettera(int c, float x, float y, float sz, float v) {
  const Glifo *g = glifo(c); if (!g) return; float k = sz / F_EM, ik = 1 / k; if (c >= '0' && c <= '9') x += (passo('0', sz) - g->p / 8.f * k) / 2; float X0 = x + g->x * k, Y0 = y + g->y * k; const uint8_t *d = FD + g->d; int w = g->w, h = g->h;
  forma(X0 + 1, Y0 + 1, X0 + w * k - 1, Y0 + h * k - 1, v, k * (F_SP - 1), [=](float X, float Y) { float u = (X - X0) * ik - .5f, q = (Y - Y0) * ik - .5f; int i = (int)floorf(u), j = (int)floorf(q); if (i < 0 || j < 0 || i >= w - 1 || j >= h - 1) return 1e3f; u -= i; q -= j; const uint8_t *p = d + j * w + i; float s = mix(mix(p[0], p[1], u), mix(p[w], p[w + 1], u), q); return (128 - s) * F_SP / 127.f * k; });
}
static void scritta(const char *s, float x, float y, float sz, float v, int al = 0, const char *fine = nullptr) { // y = linea di base; al: 0 sinistra, 1 centro, 2 destra
  if (al) x -= larg(s, fine, sz) * al / 2; int c; while (*s && s != fine) { s = utf(s, &c); if (c != ' ') lettera(c, x, y, sz, v); x += passo(c, sz); }
}
// compare decifrandosi: gli ultimi caratteri sono ancora codice
static int decifra(const char *s, const char *fine, float x, float y, float sz, float v, int da, float fin) {
  static const char Q[] = "0123456789<>/=+#"; int c, i = da; while (*s && s != fine) { s = utf(s, &c); float r = fin - i; if (r > 0 && c != ' ') { if (r < 4) lettera(Q[(int)(caso(i * 31 + (int)(TT * 22)) * 16)], x, y, sz, v * .55f); else lettera(c, x, y, sz, v); } x += passo(c, sz); i++; } return i;
}

// ---------------------------------------------------------------- stili degli occhi
static float agita() { return emo == ARRABBIATO || emo == ENTUSIASTA ? .8f : emo == SPAVENTATO || emo == STORDITO ? 1 : emo == DIVERTITO || emo == SORPRESO ? .5f : emo == ASSONNATO || emo == TRISTE || emo == ANNOIATO ? .05f : .2f; }
static float giroA = 0; // rotazione degli anelli, avanza con l'emozione
static float ap[2]; static float CS = 1, SN = 0, CX = 160, CY = 85;
static void ruota(float &x, float &y) { float a = x * CS - y * SN; y = x * SN + y * CS; x = a; }
static void palpebre(float cx, float cy, float R, int d, float a) { // due lame che chiudono l'ottica
  float ch = clampf(1 - a, 0, 1), su = clampf(F.t + ch * .5f, 0, .5f + ch * .5f), giu = clampf(F.b * .75f + ch * .5f, 0, .5f), k = F.k * d * .8f, n = 1 / sqrtf(1 + k * k), y0 = -R + su * 2 * R, y1 = R - giu * 2 * R; nTG = 0;
  if (su > .01f || fabsf(k) > .02f) TG[nTG++] = {-k * n, -n, -n * (cy + y0 + k * cx) }; if (giu > .01f) TG[nTG++] = {0, 1, cy + y1};
}
static void lame(float cx, float cy, float R, int d, float a, float v) { // bordo delle lame
  float ch = clampf(1 - a, 0, 1), su = clampf(F.t + ch * .5f, 0, .5f + ch * .5f), giu = clampf(F.b * .75f + ch * .5f, 0, .5f), k = F.k * d * .8f, y0 = -R + su * 2 * R, y1 = R - giu * 2 * R;
  if (su > .03f || fabsf(k) > .03f) { float L = sqrtf(fmaxf(0, R * R - y0 * y0)) + 5; linea(cx - L, cy + y0 + k * L, cx + L, cy + y0 - k * L, 2, v, 5); } if (giu > .03f) { float L = sqrtf(fmaxf(0, R * R - y1 * y1)) + 5; linea(cx - L, cy + y1, cx + L, cy + y1, 2, v, 5); }
}
static void sFessure() { // due lame di luce a segmenti
  for (int d = -1; d <= 1; d += 2) { float a = ap[d > 0], h0 = 17 * powf(a, 2.1f) * (1 - F.t * .75f) * (1 - F.b * .55f);
    for (int i = -4; i <= 4; i++) { float q = i / 4.f, x = d * 58 + q * 36, y = -F.k * d * q * 26 - F.b * 24 * (1 - q * q) + F.b * 9 + F.t * 6, g = q - clampf(F.x / 48, -1, 1); g = expf(-g * g * 3.2f); float h = fmaxf(1.6f, h0 * (1.08f - .3f * q * q) + livOut * 15 * onda(TT * 13 + i * 3.7f + d * 9)); ruota(x, y); barra(CX + x, CY + y, 6.6f, h, 1, .4f + .6f * g, 7, CS, SN); } }
}
static void sOttiche() { // due obiettivi con anelli e lame
  for (int d = -1; d <= 1; d += 2) { float a = ap[d > 0], x = d * 66, y = 0; ruota(x, y); float cx = CX - F.x * .3f + x, cy = CY - F.y * .3f + y, R = 47, f = clampf(a, .3f, 1.3f); palpebre(cx, cy, R, d, a);
    arco(cx, cy, R, 1.3f, 0, 7, .5f); for (int i = 0; i < 24; i++) raggio(cx, cy, R - 6, R - (i % 6 ? 4 : 1.5f), i * PI2 / 24 + F.x * .012f * d, 1.2f, .45f);
    for (int i = 0; i < 3; i++) { float q = giroA * d + i * PI2 / 3; arco(cx, cy, 33.5f, 4.5f, q, q + .75f + .7f * f, .62f, 4); } arco(cx, cy, 25, 1, 0, 7, .3f);
    float gx2 = cx + F.x * .24f, gy2 = cy + F.y * .3f; arco(gx2, gy2, 9 + 7 * f + livOut * 6, 2, 0, 7, .95f, 7); disco(gx2, gy2, 3 + 3.5f * f + livOut * 3, 1, 13); nTG = 0; lame(cx, cy, R, d, a, .8f); }
}
static void sVisore() { // una sola fessura larga con la luce che scorre
  float a = (ap[0] + ap[1]) / 2, c = clampf(F.x / 62, -.85f, .85f) + (viso.c ? 0 : .28f * sinf(TT * 1.1f)), ag = agita();
  for (int i = 0; i < 33; i++) { float q = i / 16.f - 1, m = fabsf(q), x = q * 134, y = F.k * 46 * (.55f - m) + F.b * 30 * (.4f - q * q), g = q - c; g = expf(-g * g * 16) + .38f * expf(-g * g * 2.6f);
    float h = 3 + (4 + 30 * fminf(1, g)) * powf(a, 1.6f) * (1 - F.t * .7f) * (1 - F.b * .35f) + (livOut * 34 + ag * 3) * onda(TT * (6 + ag * 9) + i * 1.9f) * (1.05f - m); ruota(x, y); barra(CX - F.x * .5f + x, CY + y, 4.4f, h, 1, (.16f + .84f * fminf(1, g + livOut * .4f)), 5, CS, SN); }
  for (int s = -1; s <= 1; s += 2) { float x0 = -146, x1 = 146, y0 = s * 34.f, y1 = y0; ruota(x0, y0); ruota(x1, y1); linea(160 + x0, 85 + y0, 160 + x1, 85 + y1, 1, .22f); }
}
static void sNucleo() { // un solo nucleo circondato da uno spettro
  float a = (ap[0] + ap[1]) / 2, cx = 160 + F.x * .45f, cy = 85 + F.y * .5f, ag = agita(), f = clampf(a, .2f, 1.3f); palpebre(cx, cy, 58, 0, a);
  for (int i = 0; i < 72; i++) { float q = i * PI2 / 72 + F.piega * .0174f, n = onda(TT * (1.2f + ag * 7) + i * .43f) * onda(i * .31f - TT * .7f); raggio(cx, cy, 45, 47.5f + n * (5 + ag * 15 + livOut * 26), q, 1.7f, .4f + .6f * n, 0); }
  arco(cx, cy, 40, 1.2f, 0, 7, .5f); for (int i = 0; i < 4; i++) { float q = -giroA + i * PI2 / 4; arco(cx, cy, 31, 3, q, q + .5f + .6f * f, .6f, 4); }
  float gx2 = cx + F.x * .16f, gy2 = cy + F.y * .2f; arco(gx2, gy2, 12 + 8 * f + livOut * 4, 1.5f, 0, 7, .8f, 5); disco(gx2, gy2, 4 + 6 * f + livOut * 4, 1, 16); nTG = 0; lame(cx, cy, 58, 0, a, .8f);
  for (int s = 0; s < 2; s++) arco(160, 85, 118, 2, s * PI2 / 2 - .3f + F.piega * .0174f, s * PI2 / 2 + .3f + F.piega * .0174f, .3f);
}
static float cuore(float x, float y) { // distanza da un cuore alto circa 1, punta in (0,0), y in su
  x = fabsf(x); if (y + x > 1) return lun(x - .25f, y - .75f) - .35355f; float a = x * x + (y - 1) * (y - 1), k = .5f * fmaxf(x + y, 0), b = (x - k) * (x - k) + (y - k) * (y - k); return sqrtf(fminf(a, b)) * (x > y ? 1 : -1);
}
static float dOcchio(int d, float X, float Y, bool figure) { // distanza dall'occhio pieno, usata da Matrice e Prima versione
  float x = X - CX, y = Y - CY, lx = x * CS + y * SN - d * 55, ly = y * CS - x * SN, a = ap[d > 0], w = 61, h = fmaxf(4, 83 * a); int fo = figure ? F.forma : 0;
  if (fo == 1) { float u = 61 * (1 + livOut * .12f) * clampf(a, .1f, 1); return cuore(lx / u, .55f - ly / u) * u; }
  if (fo == 2) { float r = lun(lx, ly / clampf(a, .1f, 1)), q = r / 11.3f - d * atan2f(ly, lx) / PI2 - TT * 1.4f; q -= floorf(q); return fmaxf((fabsf(q - .5f) - .27f) * 11.3f, r - 37); }
  if (fo == 3) { float r = lun(lx, ly) + 1e-3f, q = atan2f(lx, -ly) + .12f * sinf(TT * 6) * d; q = fabsf(q - PI2 / 5 * floorf(q / (PI2 / 5) + .5f)); float R = 44 * clampf(a, .1f, 1), px = r * cosf(q), py = r * sinf(q), ex = R * .5f * .809f, ey = R * .5f * .588f, nx = ey, ny = R - ex, n = 1 / lun(nx, ny); return ((px - R) * nx + py * ny) * n - 3; }
  float r = fminf(w, h) * .3f, qx = fabsf(lx) - w / 2 + r, qy = fabsf(ly) - h / 2 + r, D = (qx > 0 && qy > 0 ? lun(qx, qy) : fmaxf(qx, qy)) - r, k = F.k * h * .75f / w, top = -h / 2 + F.t * h;
  if (F.t > .01f || fabsf(F.k) > .01f) D = fmaxf(D, (top - d * k * lx - ly) / sqrtf(1 + k * k)); if (F.b > .01f) { float rx = w * .95f, ry = w * .75f, ey = h / 2 + ry - F.b * h * .95f; D = fmaxf(D, (1 - lun(lx / rx, (ly - ey) / ry)) * ry); } return D;
}
static void sMatrice() { // pannello di celle luminose
  for (int j = 0; j < 21; j++) for (int i = 0; i < 40; i++) { float x = 4 + i * 8.f, y = 5 + j * 8.f, D = fminf(dOcchio(-1, x, y, false), dOcchio(1, x, y, false)), on = clampf(.5f - D / 7, 0, 1), sc = .5f + .5f * onda(TT * 5 + caso(i * 41 + j) * 60), v = .07f + on * (.62f + .3f * sc) + (D > 0 && D < 26 ? .1f * sc * (1 - D / 26) : 0); if (livOut > .03f && on > 0) v *= 1 - livOut * .5f * onda(TT * 16 + i * 2.1f); barra(x, y, 5.6f, 5.6f, 1, v, 0); }
}
static void sPrima() { for (int d = -1; d <= 1; d += 2) { float x = CX + d * 55 * CS, y = CY + d * 55 * SN; forma(x - 52, y - 58, x + 52, y + 58, 1, 14, [=](float X, float Y) { return dOcchio(d, X, Y, true); }); } }

static float storia[40];
// ---------------------------------------------------------------- nebulosa: un guscio sottile e un cuore di fibre
// Riferimento dell'utente: una nebulosa planetaria. Guscio celeste trasparente, dentro due lobi di fibre arancio, una stella al centro.
// Due colori: il guscio e le stelle stanno in fb, le fibre in fb2. k3_colore li unisce.
// rag raggio del guscio in pixel, cal calore delle fibre, gus guscio, sfi quanto si sfibra, spi vortice, div lobi separati, flu fibre che spingono fuori, giu ricadono, bat battito, tr tremito, vel velocità, tur turbolenza
struct Mente { float rag, cal, gus, sfi, spi, div, flu, giu, bat, tr, vel, tur; };
static const Mente MEN[NEMO] = {
  {68, 1, .95f, 0, .1f, .15f, .25f, 0, 0, 0, .8f, .5f}, {80, 1.1f, .9f, .1f, .1f, .1f, .5f, 0, .2f, 0, 1.2f, .6f}, {72, .95f, .9f, .05f, .35f, .2f, .3f, 0, 0, 0, 1.2f, .6f}, {58, .6f, .5f, .45f, 0, .1f, -.1f, 1, 0, 0, .55f, .4f},
  {74, 1.35f, .5f, 1, 0, 0, 1.3f, 0, 0, .25f, 2.4f, 1.1f}, {185, 1.05f, 1, .15f, 0, .3f, 1.2f, 0, 0, 0, 1.4f, .6f}, {48, .4f, .45f, 0, 0, .05f, 0, .4f, 0, 0, .35f, .3f}, {70, .95f, .8f, .1f, 1, .1f, .1f, 0, 0, 0, 1.3f, .5f},
  {66, .8f, .75f, .15f, .25f, 1, .1f, 0, 0, 0, 1.1f, .9f}, {74, 1.1f, .9f, 0, 0, .1f, .3f, 0, 1, 0, .9f, .4f}, {21, 1.2f, 1.3f, 0, 0, 0, -.5f, 0, 0, 1, 1.8f, .8f}, {80, .75f, .5f, .55f, 1.8f, .2f, .1f, 0, 0, .1f, 1.5f, 1},
  {64, .9f, .8f, 0, .5f, .3f, .1f, 0, 0, 0, .9f, .5f}, {58, .5f, .55f, .1f, 0, .1f, 0, .5f, 0, 0, .35f, .3f}, {205, 1.35f, 1, .5f, .4f, .1f, 1.5f, 0, .3f, 0, 2, .9f}, {68, .7f, .8f, .1f, 0, .1f, .2f, .3f, .5f, 0, .7f, .4f},
  {40, .3f, 1.3f, 0, 0, 0, -.3f, .1f, 0, 0, .5f, .3f}, {84, 1.15f, .9f, .2f, .3f, .15f, .7f, 0, .5f, 0, 1.7f, .8f},
};
// grandezza dell'iride e apertura della pupilla, scala del buco nero (pixel per unità), nell'ordine delle emozioni
static const float RAGI[NEMO] = {74, 78, 80, 66, 78, 118, 68, 74, 74, 80, 58, 76, 74, 70, 128, 80, 66, 80}, PUP[NEMO] = {.34f, .4f, .43f, .3f, .17f, .6f, .3f, .27f, .36f, .52f, .15f, .36f, .28f, .27f, .5f, .5f, .2f, .42f};
static const float RAGB[NEMO] = {9.6f, 10.6f, 10.4f, 7.2f, 11, 23, 7.4f, 9.6f, 9.4f, 10.4f, 3.6f, 9.6f, 9.4f, 8, 25, 9.6f, 6, 11.2f};
static float pup = .34f, gx3 = 0; static int stileM = 6; 
static Mente M = {4, 0, 0, 0, .1f, .1f, .2f, 0, 0, 0, 1, .5f}; static float fase = 0, ragV = 0, urto = 1, giroM = 0, calR = 240, calG = 138, calB = 40; static int emoPrima = 0;
static uint8_t RU[4096]; static bool ruPronto = false; // rumore: una griglia casuale, ripetuta
static inline float ru(float x, float y) { int i = (int)floorf(x), j = (int)floorf(y); float f = x - i, g = y - j; f = f * f * (3 - 2 * f); g = g * g * (3 - 2 * g); int a = (j & 63) << 6, b = ((j + 1) & 63) << 6, c = i & 63, d = (i + 1) & 63; return mix(mix(RU[a | c], RU[a | d], f), mix(RU[b | c], RU[b | d], f), g) * (1 / 255.f); }
enum { TX = 256 }; static LENTA uint8_t FIB[TX * TX]; // la trama delle fibre, calcolata una volta sola e ripetibile sui bordi
static float gradi(float x, float y, int per, int seme) { // rumore a gradiente, periodico
  int i = (int)floorf(x), j = (int)floorf(y); float f = x - i, g = y - j, v[4]; for (int k = 0; k < 4; k++) { int a = i + (k & 1), b = j + (k >> 1); a = ((a % per) + per) % per; b = ((b % per) + per) % per; float q = caso(a * 131 + b * 7919 + seme * 104729) * PI2; v[k] = cosf(q) * (f - (k & 1)) + sinf(q) * (g - (k >> 1)); }
  f = f * f * f * (f * (f * 6 - 15) + 10); g = g * g * g * (g * (g * 6 - 15) + 10); return mix(mix(v[0], v[1], f), mix(v[2], v[3], f), g) * 1.41f;
}
enum { IA = 512, IR = 128 }; static LENTA uint8_t FIR[IA * IR]; // fibre dell'iride: angolo per raggio
static void posa(float *T, float x, float y, float w, int A, int B, bool giro) { int i = (int)x, j = (int)y; float f = x - i, g = y - j; int c = (i + 1) % A, d = giro ? (j + 1) % B : (j + 1 < B ? j + 1 : j); i %= A; j %= B; T[j * A + i] += w * (1 - f) * (1 - g); T[j * A + c] += w * f * (1 - g); T[d * A + i] += w * (1 - f) * g; T[d * A + c] += w * f * g; }
static inline float fir(float a, float r) { r = clampf(r, 0, IR - 1.01f); int i = (int)floorf(a), j = (int)r; float f = a - i, g = r - j; const uint8_t *p = FIR + j * IA; int c = i & (IA - 1), d = (i + 1) & (IA - 1); return mix(mix(p[c], p[d], f), mix(p[IA + c], p[IA + d], f), g) * (1 / 255.f); }
static void fibreNascono() {
  for (int i = 0; i < 4096; i++) RU[i] = (uint8_t)(caso(i * 3 + 1) * 255);
  float *T = (float *)calloc(TX * TX, sizeof(float)), *V = (float *)calloc(IA * IR, sizeof(float)); if (!T || !V) { free(T); free(V); return; }
  static float px[33][33], py[33][33]; for (int j = 0; j <= 32; j++) for (int i = 0; i <= 32; i++) { auto pot = [](float a, float b) { return gradi(a * 4, b * 4, 4, 1) + .55f * gradi(a * 9, b * 9, 9, 2) + .3f * gradi(a * 16, b * 16, 16, 3); }; float u = i / 32.f, v = j / 32.f, e = .008f, a = (pot(u, v + e) - pot(u, v - e)) / e, b = -(pot(u + e, v) - pot(u - e, v)) / e, l = lun(a, b) + 1.2f; px[j][i] = a / l; py[j][i] = b / l; }
  for (int k = 0; k < 7600; k++) { float x = caso(k * 3 + 1) * TX, y = caso(k * 3 + 2) * TX, w = .25f + caso(k * 3 + 3); int n = 14 + (int)(caso(k * 5) * 30); float dev = (caso(k * 11) - .5f) * 2.4f, cur = (caso(k * 13) - .5f) * .11f; for (int t = 0; t < n; t++) { float gx = x / 8, gy = y / 8; int i = (int)gx & 31, j = (int)gy & 31; float f = gx - floorf(gx), g = gy - floorf(gy); float vx = mix(mix(px[j][i], px[j][i + 1], f), mix(px[j + 1][i], px[j + 1][i + 1], f), g), vy = mix(mix(py[j][i], py[j][i + 1], f), mix(py[j + 1][i], py[j + 1][i + 1], f), g); { dev += cur; float c = cosf(dev), s3 = sinf(dev), z = vx * c - vy * s3; vy = vx * s3 + vy * c; vx = z; } x = fmodf(x + vx + TX, TX); y = fmodf(y + vy + TX, TX); float s2 = sinf(3.14159f * t / n) * w; posa(T, x, y, s2, TX, TX, true); } }
  float md = 0; for (int i = 0; i < TX * TX; i++) md += T[i]; md /= TX * TX; for (int i = 0; i < TX * TX; i++) FIB[i] = (uint8_t)(clampf((T[i] / md - .30f) / 2.5f, 0, 1) * 255);
  for (int k = 0; k < 3400; k++) { float x = caso(k * 7 + 1) * IA, a = caso(k * 7 + 2), y = a * a * .62f * IR, w = .3f + .9f * caso(k * 7 + 3) * caso(k * 7 + 5), L = IR * (.22f + .62f * caso(k * 7 + 4)); for (int t = 0; t < (int)L && y < IR - 1; t++) { x += gradi(x / 16 + 3, y / 19, IA / 16, 21) * .42f + gradi(x / 32, y / 40, IA / 32, 22) * .5f + sinf(y * (.05f + .09f * caso(k * 19)) + k) * (.2f + .45f * caso(k * 23)) + (caso(k * 17) - .5f) * .7f; x = fmodf(x + IA, IA); y += 1; posa(V, x, y, powf(sinf(3.14159f * t / L), .7f) * w, IA, IR, false); } }
  for (int j = 0; j < IR; j++) { md = .12f; for (int i = 0; i < IA; i++) md += V[j * IA + i] / IA; for (int i = 0; i < IA; i++) FIR[j * IA + i] = (uint8_t)(clampf((V[j * IA + i] / md - .25f) / 2.9f, 0, 1) * 255); } free(T); free(V);
  ruPronto = true;
}
static inline float fib(float x, float y) { int i = (int)floorf(x), j = (int)floorf(y); float f = x - i, g = y - j; const uint8_t *a = FIB + ((j & 255) << 8), *b = FIB + (((j + 1) & 255) << 8); int c = i & 255, d = (i + 1) & 255; return mix(mix(a[c], a[d], f), mix(b[c], b[d], f), g) * (1 / 255.f); }
static void menteAvanti(float dt) {
  if (stile < 6 || stile > 8) return; if (stile != stileM) { stileM = stile; M.rag = 6; ragV = 0; } if (!ruPronto) fibreNascono();
  Mente o = MEN[emo]; float base = stile == 7 ? RAGI[emo] : stile == 8 ? RAGB[emo] : o.rag, pu = PUP[emo]; o.rag = 100; float s = dt / 1000, q = 1 - expf(-s * 3.2f), t = (float)fmod(now / 1000, 4096); o.rag *= (1 + umore * .16f) * (.84f + .25f * energia); o.cal *= .72f + .4f * energia + umore * .15f; o.vel *= .65f + .55f * energia; o.giu -= umore * .15f; uint32_t col = EMO[emo].col ? EMO[emo].col : 0xf08a28;
  if (dorme) { o = MEN[ASSONNATO]; base = stile == 7 ? 70 : stile == 8 ? 7.2f : 44; pu = .3f; o.rag = 100 + 12 * sinf(t * 1.25f); o.cal = .22f + .1f * sinf(t * 1.25f); o.gus = .32f; o.vel = .2f; } else if (vista == V_PENSA) { o.spi = 1.7f; o.vel = 2; o.cal = 1.15f; o.rag = 102 + 9 * sinf(t * 1.7f); pu = .3f + .07f * sinf(t * 2.6f); } else if (vista == V_ASCOLTA) { o.rag = 88 + (stile == 7 ? 30 : 72) * storia[0]; pu = .3f + .32f * storia[0]; o.flu = .3f + storia[0]; o.gus = 1.1f; } else if (emo == NEUTRO) o.rag *= 1 + .13f * sinf(t * .6f) + .07f * sinf(t * .23f + 1);
  if (emo != emoPrima) { emoPrima = emo; urto = 0; } urto = fminf(1, urto + s * .9f); o.rag += livOut * 20; pu += livOut * .2f; o.cal += livOut * .5f;
  float b = o.bat * powf(fmaxf(0, sinf(t * 5.2f)), 5) + o.bat * .5f * powf(fmaxf(0, sinf(t * 5.2f - .9f)), 7); o.rag *= 1 + (stile == 7 ? .07f : .2f) * b; pu *= 1 + .3f * b; o.cal += b * .5f; o.rag *= base * .01f; pup = mix(pup, pu * (1 + .06f * sinf(t * .9f) * sinf(t * .37f)), 1 - expf(-s * (pu < pup ? 9 : 5)));
  for (float r = s; r > 0; r -= .01f) { float h = fminf(r, .01f), k = emo == SPAVENTATO ? 170.f : 55.f; ragV += ((o.rag - M.rag) * k - ragV * 10) * h; M.rag = clampf(M.rag + ragV * h, 3, 250); }
  float *a = &M.cal, *c = &o.cal; for (int i = 0; i < 11; i++) a[i] = mix(a[i], c[i], q); fase = fmodf(fase + s * M.vel, 4096); giroM += s * M.spi * .5f; giroM = fmodf(giroM, PI2);
  calR = mix(calR, col >> 16 & 255, q); calG = mix(calG, col >> 8 & 255, q); calB = mix(calB, col & 255, q);
}
static void stella(float x, float y, float r, float v, float l) { // con le punte di diffrazione, come nella foto
  disco(x, y, r, v, r * 3.5f); if (l < 3) return; for (int i = 0; i < 3; i++) { float a = PI2 / 12 + i * PI2 / 6, c = cosf(a), s = sinf(a), k = i == 1 ? 1.25f : 1; for (int d = -1; d <= 1; d += 2) for (int p = 0; p < 3; p++) linea(x + d * c * l * k * p / 3, y + d * s * l * k * p / 3, x + d * c * l * k * (p + 1) / 3, y + d * s * l * k * (p + 1) / 3, .8f, v * (.62f - .24f * p)); }
}
static void cielo(float cx, float cy, float R) { // stelle ferme, si spostano appena con lo sguardo; dietro a un corpo opaco di raggio R non si vedono
  for (int i = 0; i < 74; i++) { float g = caso(i * 17 + 3), k = .1f + .16f * g, x = caso(i * 7 + 1) * 344 - 12 + F.x * k, y = caso(i * 11 + 5) * 190 - 10 + F.y * k, tw = .7f + .3f * sinf(TT * (1 + 2 * g) + i); if ((x < 62 && y < 26) || (R > 0 && lun(x - cx, y - cy) < R + 8)) continue; if (i < 6) stella(x, y, .9f, .62f * tw, 7 + 7 * g); else disco(x, y, .3f + .35f * g * g, (.24f + .6f * g * g) * tw); }
}
// il gas si calcola alla misura vera dello schermo; il simulatore e l'app lo ingrandiscono, stelle e scritte restano nitide
#ifdef __wasm__
static uint8_t g1[K3_W * K3_H], g2[K3_W * K3_H];
static void pianiGas(uint8_t *&a, uint8_t *&b) { memset(g1, 0, sizeof g1); memset(g2, 0, sizeof g2); a = g1; b = g2; }
static void versaGas() { const int LW = K3_W * Z; static int px[K3_W * ZMAX], pf[K3_W * ZMAX]; for (int x = 0; x < LW; x++) { int q = (x * 2 + 1) * 128 / Z - 128; if (q < 0) q = 0; px[x] = q >> 8; pf[x] = q & 255; if (px[x] >= K3_W - 1) { px[x] = K3_W - 2; pf[x] = 255; } }
  for (int y = 0; y < K3_H * Z; y++) { int q = (y * 2 + 1) * 128 / Z - 128; if (q < 0) q = 0; int j = q >> 8, f = q & 255; if (j >= K3_H - 1) { j = K3_H - 2; f = 255; } const uint8_t *a = g1 + j * K3_W, *c = g2 + j * K3_W; uint8_t *o1b = fb + y * LW, *o2b = fb2 + y * LW;
    for (int x = 0; x < LW; x++) { int i = px[x], h = pf[x], v = ((a[i] * (256 - h) + a[i + 1] * h) * (256 - f) + (a[i + K3_W] * (256 - h) + a[i + K3_W + 1] * h) * f) >> 16; o1b[x] = (uint8_t)(o1b[x] + v * (255 - o1b[x]) / 255); o2b[x] = (uint8_t)(((c[i] * (256 - h) + c[i + 1] * h) * (256 - f) + (c[i + K3_W] * (256 - h) + c[i + K3_W + 1] * h) * f) >> 16); } } }
#else
static void pianiGas(uint8_t *&a, uint8_t *&b) { a = fb; b = fb2; } static void versaGas() {}
#endif
static inline void metti(uint8_t *C, int k, float v) { if (v > .008f) { uint8_t &p = C[k]; p = (uint8_t)(p + clampf(v * velo, 0, 1) * (255 - p)); } }
static inline float ang(float y, float x) { float a = fabsf(x), b = fabsf(y), t = fminf(a, b) / (fmaxf(a, b) + 1e-9f), q = t * t; float z = ((-.0464964749f * q + .15931422f) * q - .327622764f) * q * t + t; if (b > a) z = 1.57079637f - z; if (x < 0) z = 3.14159274f - z; return y < 0 ? -z : z; }
static void sNebulosa() {
  float R = M.rag, mX = 160 + F.x * .5f * clampf(1.4f - R / 130, .15f, 1) + sinf(TT * 61) * 2.2f * M.tr, mY = 85 + F.y * .45f * clampf(1.4f - R / 130, .15f, 1) + sinf(TT * 47) * 1.6f * M.tr, buio = (now < occhioDaFino[0] || now < occhioDaFino[1] ? .3f : 1), lu = buio * (1 - .3f * batte);
  cielo(0, 0, 0);
  enum { GW = 42, GH = 24 }; static float gx2[GW * GH], gy2[GW * GH], gm[GW * GH]; float iR = 1 / R, f1 = fase * .11f; // masse e correnti lente: bastano pochi punti
  for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) { float u = (i * 8 - mX) * iR, v = (j * 8 - mY) * iR; int k = j * GW + i; gx2[k] = ru(u * 1.7f + 9, v * 1.7f + 5 + f1) - .5f; gy2[k] = ru(u * 1.7f + 31 - f1, v * 1.7f + 40) - .5f; gm[k] = ru(u * 2.7f + 50, v * 2.7f + 12 - f1 * .8f) * .62f + ru(u * 5.6f + 22 + f1, v * 5.6f + 3) * .38f; }
  // il gas si calcola alla misura vera dello schermo; il simulatore e l'app lo ingrandiscono, stelle e scritte restano nitide
  uint8_t *C1, *C2; pianiGas(C1, C2);
  const int W = K3_W, H = K3_H; float est = 1.22f + M.sfi * .75f, ov = 1 + M.div * .24f, sc = 138 * powf(clampf(R / 66, .3f, 4), .45f), ph = fase * .21f, p1 = ph - floorf(ph), p2 = ph + .5f - floorf(ph + .5f), w1 = 1 - fabsf(2 * p1 - 1), w2 = 1 - w1, wn = 1 / sqrtf(w1 * w1 + w2 * w2), o1 = floorf(ph) * 37, o2 = floorf(ph + .5f) * 53 + 90, cg = cosf(giroM), sg = sinf(giroM);
  float lx = F.x * .0045f, ly = F.y * .0045f, vib = livOut * .05f + (vista == V_ASCOLTA ? storia[0] * .05f : 0), uR = urto * 2.1f, uF = (1 - urto) * (1 - urto); int a0 = (int)fmaxf(0, mX - R * est * ov), a1 = (int)fminf(W - 1, mX + R * est * ov), b0 = (int)fmaxf(0, mY - R * est * 1.05f), b1 = (int)fminf(H - 1, mY + R * est * 1.05f);
  for (int y = b0; y <= b1; y++) { float Y = y + .5f, gj = Y / 8; int j = (int)gj; gj -= j; for (int x = a0; x <= a1; x++) {
    float X = x + .5f, u = (X - mX) * iR / ov, v = (Y - mY) * iR, r = lun(u, v) + 1e-4f; if (r > est) continue; float bx = u / r, by = v / r, gi = X / 8; int i = (int)gi; gi -= i; const int k = j * GW + i;
    float cx = mix(mix(gx2[k], gx2[k + 1], gi), mix(gx2[k + GW], gx2[k + GW + 1], gi), gj), cy = mix(mix(gy2[k], gy2[k + 1], gi), mix(gy2[k + GW], gy2[k + GW + 1], gi), gj), ma = mix(mix(gm[k], gm[k + 1], gi), mix(gm[k + GW], gm[k + GW + 1], gi), gj);
    float bordo = .97f + .05f * bx * by + .035f * (3 * bx * bx * bx - 2 * bx) + .03f * sinf(by * 3 + fase * .35f + bx) + .05f * by * by * by * (1 + M.giu); if (vib > .003f) bordo += vib * (sinf(bx * 9 + TT * 19) * sinf(by * 8 - TT * 15)); float q0 = r / bordo;
    // guscio: più luminoso dove lo si guarda di taglio, a sinistra di più, con veli lungo il bordo
    if (q0 < 1.12f) { float qi = q0 + cx * .05f, e = sqrtf(fmaxf(0, 1.0f - qi * qi)) - sqrtf(fmaxf(0, .80f - qi * qi)), lato = .5f + .5f * clampf(-bx * .85f + by * .35f + .15f, -.7f, 1), veli = fib(bx * 30 + q0 * 74 + 40 + cy * 26, by * 30 - q0 * 40 + fase * 1.5f + cx * 26), g = fmaxf(0, e) * (.4f + 1.15f * lato) * (.6f + .8f * veli * (.3f + lato)); g += qi > 1 && qi < 1.12f ? (1.12f - qi) * .45f * lato : 0; g += q0 < 1 ? .022f : 0;
      if (M.sfi > .05f) g *= clampf(1.25f - M.sfi * 1.05f + (ma - .5f) * 3.2f * M.sfi + (veli - .4f) * M.sfi, 0, 1.3f); if (uF > .02f) { float d = (r - uR) * 6; if (fabsf(d) < 1) g += (1 - d * d) * uF * .45f; } g *= M.gus * lu; if (g > .008f) { uint8_t &p = C1[y * W + x]; p = (uint8_t)(p + clampf(g * velo, 0, 1) * (255 - p)); } }
    // fibre: due lobi divisi da una fenditura, che verso l'esterno si allungano in raggi
    float raI = .9f + .5f * M.sfi + (ma - .5f) * (.42f + .8f * M.sfi) + cy * .12f; if (M.sfi > .05f) raI += M.sfi * .85f * (fib(bx * 58 + 90, by * 58 + fase * 2.5f) - .42f) * clampf(r * 2 - .5f, 0, 1); if (r > raI) continue; float lun1 = u + .07f * sinf(v * 3.2f + .6f) + cx * .14f, larg1 = .05f + .05f * clampf(-v, 0, 1) + .24f * M.div, fe = 1 - (.42f + .5f * fminf(1, M.div * 1.6f)) * expf(-lun1 * lun1 / (larg1 * larg1)), den = clampf((raI - r) * 4.2f, 0, 1) * fe; if (den < .01f) continue; den *= clampf((ma - .24f + .14f * M.cal) * 2.8f, .16f, 1.2f);
    float cr = r - (.28f + .16f * M.sfi) * r * r * r, U = bx * cr + lx * (1 - r), V = by * cr + ly * (1 - r); if (M.spi > .05f) { float g = M.spi * .75f / (r + .6f), c = cosf(g), s = sinf(g), a = U * c - V * s; V = U * s + V * c; U = a; } { float a = U * cg - V * sg; V = U * sg + V * cg; U = a; }
    float ce = fminf(1, r * 2.2f), fx = ce * bx * M.flu * .3f + cx * M.tur * .55f - ce * by * M.spi * .12f, fy = ce * by * M.flu * .3f + cy * M.tur * .55f + ce * bx * M.spi * .12f + M.giu * .22f, A = (fib((U - fx * p1) * sc + o1, (V - fy * p1) * sc + o1 * 2) * w1 + fib((U - fx * p2) * sc + o2, (V - fy * p2) * sc + o2 * 2) * w2) * wn, B = fib((U * .8f - lx * .8f) * sc * 1.55f + 130, (V * .8f - ly * .8f) * sc * 1.55f + 60 - fase * 3); // due strati: quello davanti scorre sull'altro
    float so = M.sfi * .16f * clampf(r * 1.4f - .3f, 0, 1), fi = clampf((A - so) * 1.35f, 0, 1.2f), I = den * ((.04f + .30f * den * ma * ma) * (1 - .72f * M.sfi) + fi * (.42f + .42f * fi) * (.4f + 1.1f * den * ma) + .30f * B * (.25f + 1.1f * ma * ma) * den) * M.cal * .95f; I = I / (1 + .75f * I); if (livOut > .02f) I *= 1 + livOut * 1.2f * sinf(r * 12 - TT * 24); I *= lu; if (I > .008f) { uint8_t &p = C2[y * W + x]; p = (uint8_t)(p + clampf(I * velo, 0, 1) * (255 - p)); }
  } }
  versaGas();
  if (M.cal > .25f) { piano = fb2; int nc = R > 150 ? 0 : 190; for (int k = 0; k < nc; k++) { float th = caso(k * 9 + 1) * PI2 + .05f * sinf(fase + k), c = cosf(th), s2 = sinf(th), l0 = caso(k * 9 + 2), ciuffo = ru(c * 2.2f + 20, s2 * 2.2f + 20 + fase * .1f), l = (.05f + .24f * l0 * l0 * ciuffo * 2 + M.sfi * .75f * l0 * l0) * R * (1 + livOut), x0 = mX + c * R * ov * .93f, y0 = mY + s2 * R * .95f, an = th; for (int g = 0; g < 5; g++) { an += (ru(k * 1.7f + g * .8f, fase * .55f + k) - .5f) * 1.5f + M.spi * .16f; float x1 = x0 + cosf(an) * l * .2f, y1 = y0 + sinf(an) * l * .2f + M.giu * l * .06f; linea(x0, y0, x1, y1, .55f, (.62f - .1f * g) * clampf(M.cal, .2f, 1.1f) * lu); x0 = x1; y0 = y1; } } piano = fb; } // capelli di gas che escono dal guscio
  float sx = mX + F.x * .2f, sy = mY + F.y * .2f + 4 * clampf(R / 66, 0, 1.5f), sv = clampf(.75f + .25f * M.cal + livOut * .4f, 0, 1) * buio * (1 - .8f * batte) * (dorme ? .4f : 1), rr = clampf(R / 66, .55f, 1.8f); stella(sx, sy, 1.5f * rr * (1 + livOut * .5f), sv, 15 * rr * (.8f + .35f * M.cal)); // la stella al centro è la pupilla
}
// ---- iride: un occhio fatto di fibre di luce
static void sIride() {
  float R = M.rag, k0 = clampf(1.5f - R / 130, .2f, 1), tr = M.tr, mX = 160 + F.x * .85f * k0 + sinf(TT * 61) * 2 * tr, mY = 85 + F.y * .7f * k0 + sinf(TT * 47) * 1.4f * tr, lu = now < occhioDaFino[0] || now < occhioDaFino[1] ? .3f : 1, px = F.x * .0016f, py = F.y * .0016f; // la pupilla anticipa lo sguardo
  float ap2 = clampf(1 - batte * .97f, .02f, 1), su = -1.12f + 1.5f * clampf(F.t, 0, .75f), gi = 1.12f - .85f * clampf(F.b, 0, .8f); if (dorme) { su = -.03f; gi = .05f; } su *= ap2; gi *= ap2; float kk = F.k * .75f, iR = 1 / R, est = 1.05f + M.sfi * .55f + livOut * .08f, pu = clampf(pup, .1f, .72f), ond = TT * 26, cal = clampf(M.cal, .25f, 1.4f), gus = clampf(M.gus, .4f, 1.2f), vor = M.spi * .9f, ba = fase * .10f;
  uint8_t *C1, *C2; pianiGas(C1, C2); int a0 = (int)fmaxf(0, mX - R * est - 8), a1 = (int)fminf(K3_W - 1, mX + R * est + 8), b0 = (int)fmaxf(0, mY - R * est - 8), b1 = (int)fminf(K3_H - 1, mY + R * est + 8);
  for (int y = b0; y <= b1; y++) for (int x = a0; x <= a1; x++) {
    float u = (x + .5f - mX) * iR, v = (y + .5f - mY) * iR, r = lun(u, v); if (r > est + .12f) continue; int id = y * K3_W + x;
    float c = 1 - .45f * fminf(1, u * u), ts = su * c * (su < 0 ? 1.25f : 1) - kk * u, tg2 = gi * c * 1.25f, pal = fminf(v - ts, tg2 - v) * R, m = clampf(pal * .5f + .5f, 0, 1), orlo = r < 1.02f ? expf(-pal * pal * .22f) * (ts > -.95f * c || tg2 < .95f * c ? 1 : 0) * (1 - r * r * .8f) : 0; if (orlo > .02f) metti(C1, id, orlo * .75f * gus * lu); if (m <= 0) continue; m *= lu; // palpebre di luce
    float pr = lun(u - px, v - py), a = ang(v, u), sw = r > 0 ? r : 1e-3f, q = (r - pu) / (1 - pu); // q: 0 alla pupilla, 1 al bordo
    float bordoP = (pr - pu) * R, luceP = expf(-bordoP * bordoP * .30f); metti(C2, id, luceP * (.8f + .3f * livOut) * cal * m); metti(C1, id, luceP * .22f * m); if (bordoP < 0) { metti(C2, id, .05f * clampf(1 + bordoP * .12f, 0, 1) * cal * m); continue; }
    float A = a * (IA / PI2), w1 = (ru(u * 3.1f + 20 + ba, v * 3.1f + 20) - .5f) * (3 + 9 * M.tur) * q, w2 = vor * 40 * (1 - q) * (1 - q) + giroM * (IA / PI2); // le fibre ondeggiano, e girano quando pensa
    float f1 = fir(A + w1 + w2, clampf(q, 0, 1.6f) / (1 + M.sfi * .5f) * (IR - 2)), f2 = fir(A * 1 - w1 * .7f + 170 + w2 * .6f - fase * 1.2f, clampf(q * .92f + .05f, 0, 1) / (1 + M.sfi * .5f) * (IR - 2)), f = f1 * .85f + f2 * .45f;
    float lim = 1; if (M.sfi > .04f) lim += M.sfi * .55f * fmaxf(0, fir(A * 1 + 60 + w1, 50 + 20 * sinf(fase * .3f)) * 1.5f - .15f); float fuori = clampf((lim - r) * (M.sfi > .04f ? 5 : 14), 0, 1), on = fase * .9f, imp = sinf(q * 7 - on * 3 + 3 * ru(u * 2 + 9, v * 2 + 9)), z = f * (.72f + .8f * f) * (1.0f + .28f * imp) * fuori; if (livOut > .02f) z *= 1 + livOut * 1.1f * sinf(q * 13 - ond);
    float caldo = clampf(1.18f - q * 1.75f, 0, 1), fr = clampf(q * 1.9f - .28f, 0, 1); caldo = fmaxf(caldo, M.sfi * .75f * fr); metti(C2, id, (z * 1.1f + .13f * fuori * (1 - q)) * caldo * cal * m); metti(C1, id, (z * (1 - .55f * M.sfi) * .86f + .05f * fuori) * fr * gus * m); if (caldo > .1f) metti(C1, id, z * z * .16f * caldo * m);
    float bo = (r - 1 - .012f * livOut * sinf(a * 8 + TT * 20)) * R, li = expf(-bo * bo * .42f) * .62f + (bo > 0 ? expf(-bo * .33f) * .2f : 0); if (M.sfi > .04f) li *= clampf(1.1f - M.sfi * 1.2f + ru(u * 4 + 30, v * 4 + 30) * .5f, 0, 1); metti(C1, id, li * gus * m * (.8f + .2f * clampf(-u - v, -1, 1)));
  }
  versaGas(); if (!dorme && ap2 > .5f) { float gx4 = mX + (px - pu * .62f) * R, gy4 = mY + (py - pu * .62f) * R; stella(gx4, gy4, clampf(R * .022f, .9f, 2.6f), .85f * lu, clampf(R * .1f, 4, 12)); }
}
// ---- buco nero: la luce del disco piegata dalla gravità, calcolata una volta sola
enum { BW = 141, BH = 161 }; static LENTA float BX[2][BW * BH], BZ[2][BW * BH]; static LENTA uint8_t BV[2][BW * BH], BN[BW * BH]; static bool buPronto = false; static const float BU = 11.4f, BI = .15f; // mezza figura: l'altra è allo specchio
static void bucoNasce() {
  float cs = cosf(BI), sn = sinf(BI);
  for (int j = 0; j < BH; j++) for (int i = 0; i < BW; i++) { float X = i * BU / (BW - 1) + 1e-3f, Y = (j - (BH - 1) / 2.f) * (6.9f / ((BH - 1) / 2.f)), p[3] = {X, -sn * 24 + Y * cs, -cs * 24 - Y * sn}, v[3] = {0, sn, cs}; int n = 0, id = j * BW + i; float c0 = p[1] * v[2] - p[2] * v[1], c1 = p[2] * v[0] - p[0] * v[2], c2 = p[0] * v[1] - p[1] * v[0], L2 = c0 * c0 + c1 * c1 + c2 * c2; BN[id] = 0; BV[0][id] = BV[1][id] = 0;
    for (int s = 0; s < 420; s++) { float r2 = p[0] * p[0] + p[1] * p[1] + p[2] * p[2], r = sqrtf(r2); if (r < 1.03f) { BN[id] = 255; break; } if (r > 26 && s > 20) break; float dt = clampf(r * .045f, .02f, .8f), a = -1.5f * L2 / (r2 * r2 * r) * dt; for (int k = 0; k < 3; k++) v[k] += p[k] * a; float y0 = p[1], x0 = p[0], z0 = p[2]; for (int k = 0; k < 3; k++) p[k] += v[k] * dt; if (y0 * p[1] < 0 && n < 2) { float f = y0 / (y0 - p[1]), x = x0 + (p[0] - x0) * f, z = z0 + (p[2] - z0) * f, q = x * x + z * z; if (q < 150) { BX[n][id] = x; BZ[n][id] = z; BV[n][id] = 255; n++; } } } }
  buPronto = true;
}
static void sBuco() {
  if (!buPronto) bucoNasce(); float S = M.rag, k0 = clampf(1.4f - S / 22, .15f, 1), mX = 160 + F.x * .8f * k0 + sinf(TT * 61) * 2 * M.tr, mY = 85 + F.y * .7f * k0 + sinf(TT * 47) * 1.5f * M.tr + M.giu * 5, lu = (now < occhioDaFino[0] || now < occhioDaFino[1] ? .3f : 1) * (1 - .55f * batte), an = F.piega * .0174533f - .10f + F.x * .0022f + M.div * .5f * sinf(fase * 1.1f) + M.giu * .12f + (M.spi > 1.6f ? .35f * sinf(fase * 1.7f) : 0), ca = cosf(an), sa = sinf(an), iS = 1 / S;
  cielo(mX, mY, S * 3.1f); float cal = clampf(M.cal, .16f, 1.2f), ext = 6.3f + 1.5f * clampf(M.cal, 0, 1.3f) + 1.8f * M.sfi + (vista == V_ASCOLTA ? 2.2f * storia[0] : 0), ph = fase * .16f, p1 = ph - floorf(ph), p2 = ph + .5f - floorf(ph + .5f), w1 = 1 - fabsf(2 * p1 - 1), w2 = 1 - w1, wn = 1 / sqrtf(w1 * w1 + w2 * w2), o1 = floorf(ph) * 71, o2 = floorf(ph + .5f) * 43 + 128;
  uint8_t *C1, *C2; pianiGas(C1, C2); float jet = clampf((M.spi - .7f) * 2.5f, 0, 1) + M.sfi * .6f; const float ux = (BW - 1) / BU, uy = ((BH - 1) / 2.f) / 6.9f;
  for (int y = 0; y < K3_H; y++) for (int x = 0; x < K3_W; x++) {
    float dx = (x + .5f - mX) * iS, dy = (y + .5f - mY) * iS, X = dx * ca + dy * sa, Y = dy * ca - dx * sa, sp = X < 0 ? -1 : 1; int id = y * K3_W + x; float ax = fabsf(X), rr = lun(X, Y);
    float gi = ax * ux, gj = Y * uy + (BH - 1) / 2.f; if (gi < BW - 1.01f && gj >= 0 && gj < BH - 1.01f) { int i = (int)gi, j = (int)gj, k = j * BW + i; float f = gi - i, g = gj - j, q00 = (1 - f) * (1 - g), q10 = f * (1 - g), q01 = (1 - f) * g, q11 = f * g, trasp = 1;
      for (int n = 0; n < 2; n++) { const uint8_t *V = BV[n]; float a = V[k] ? q00 : 0, b = V[k + 1] ? q10 : 0, c = V[k + BW] ? q01 : 0, d = V[k + BW + 1] ? q11 : 0, w = a + b + c + d; if (w < .02f || (n && rr < 3.05f)) continue; { float lo = 1e9f, hi = -1e9f; const int kk[4] = {k, k + 1, k + BW, k + BW + 1}; for (int e = 0; e < 4; e++) if (V[kk[e]]) { float q = BZ[n][kk[e]]; lo = fminf(lo, q); hi = fmaxf(hi, q); } if (hi - lo > 3.2f) continue; } float iw = 1 / w, hx = (BX[n][k] * a + BX[n][k + 1] * b + BX[n][k + BW] * c + BX[n][k + BW + 1] * d) * iw * sp, hz = (BZ[n][k] * a + BZ[n][k + 1] * b + BZ[n][k + BW] * c + BZ[n][k + BW + 1] * d) * iw, r = lun(hx, hz); if (r < 2.4f || r > ext + 1.2f) continue;
        float th = ang(hz, hx), om = 4.6f / (r * sqrtf(r)) * 256 / PI2 * 3.2f, B = th * (256 / PI2), rt = r * 46, n1 = fib(B - om * (p1 - .5f) * 3 - fase * 5 + o1, rt + o1) , n2 = fib(B - om * (p2 - .5f) * 3 - fase * 5 + o2, rt + o2), fi = (n1 * w1 + n2 * w2) * wn, nu = ru(cosf(th - fase * .35f) * 2.2f + 20, sinf(th - fase * .35f) * 2.2f + 20 + r * .5f), e = ext + (nu - .5f) * (1.2f + 5 * M.sfi);
        float I = clampf((r - 2.55f) * 3.2f, 0, 1) * clampf((e - r) * .36f, 0, 1) * (.15f + 1.0f * fi * (.4f + nu)) * powf(3.f / r, 1.15f) * (1 - .45f * hx / r) * w * trasp * 1.3f; if (livOut > .02f) I *= 1 + livOut * 1.3f * sinf(r * 2.6f - TT * 22); if (M.sfi > .05f) I *= .55f + 1.1f * fi * (1 + M.sfi); I *= cal * lu; float bi = clampf(1.5f - (r - 2.6f) * .55f, 0, 1); metti(C2, id, I * 1.15f); metti(C1, id, I * I * bi * .32f); trasp *= 1 - .6f * clampf(I * 1.6f, 0, 1); } }
    { float f = (rr - 2.62f) * S; metti(C2, id, expf(-f * f * .55f) * .55f * cal * lu); metti(C1, id, expf(-f * f * .8f) * .16f * cal * lu); } float ali = (rr - 2.62f) * S; if (ali > -3 && ali < 26) metti(C2, id, (ali > 0 ? expf(-ali * .16f) * .10f : 0) * cal * lu); // alone
    if (jet > .02f && fabsf(Y) > 1.6f) { float h = fabsf(Y), l = .16f + h * .075f, g = X / l + (ru(h * 1.3f - fase * 5, Y > 0 ? 3 : 9) - .5f) * 1.4f, f = expf(-g * g) * clampf((h - 1.6f) * .8f, 0, 1) * clampf(1.25f - h * .12f, 0, 1) * (.55f + .6f * ru(h * 2.4f - fase * 7, 5)); metti(C1, id, f * fminf(1, jet) * .75f * lu); metti(C2, id, f * M.sfi * .6f * cal * lu); } // getti ai poli
    if (urto < 1) { float d = (rr - 2.6f - urto * 16) * 1.4f, e = 1 - urto; if (d > -1 && d < 1) metti(C2, id, (1 - d * d) * e * e * .35f); }
  }
  versaGas();
}
// ---- campo di luci: un tappeto di pallini luminosi, senza volto. L'altezza e la luce raccontano come sta
// on onda lenta, fr fitta, pk rilievo al centro, an cerchi che si allargano, ja asprezza, sp vortice, ba battito, tr tremito, gi abbassato, lu luce, ve velocità, ra quanto è raccolta la luce; c0 colore profondo, c1 colore acceso
struct Campo { float on, fr, pk, an, ja, sp, ba, tr, gi, lu, ve, ra; uint32_t c0, c1; };
static const Campo CAM[NEMO] = {
  {.27f, 1, 0, 0, 0, 0, 0, 0, 0, 1.02f, .55f, 0, 0x1a64dc, 0x96dcff}, {.34f, 1.15f, .12f, .12f, 0, 0, .12f, 0, -.04f, 1.05f, 1, 0, 0xe07a1c, 0xffe0a0}, {.20f, 1, .55f, .06f, 0, 0, 0, 0, 0, .95f, .8f, .25f, 0x0f7ab8, 0xa8f0ff}, {.10f, .7f, -.32f, 0, 0, 0, 0, 0, .16f, 1.25f, .22f, .1f, 0x2848b0, 0x6f94d8},
  {.10f, 1.2f, .1f, 0, 1.0f, 0, 0, .02f, 0, 1.1f, 1.5f, 0, 0xc81408, 0xff8a4a}, {.08f, 1, 1.35f, .34f, 0, 0, 0, 0, 0, 1.2f, 1, .15f, 0xd8701c, 0xfff0cc}, {.09f, .7f, 0, 0, 0, 0, 0, 0, .1f, 1.1f, .2f, 0, 0x2848b0, 0x7ea4e8}, {.10f, 1, .10f, 0, 0, .55f, 0, 0, 0, .9f, .8f, .1f, 0x3a3ad0, 0xb8c0ff},
  {.30f, 1.7f, 0, 0, .20f, .15f, 0, 0, 0, .8f, .9f, 0, 0x2a5aa8, 0xb0e0c8}, {.16f, 1, .22f, .04f, 0, 0, .55f, 0, 0, 1.25f, .6f, .3f, 0xd23a6e, 0xffb4c4}, {.03f, 1, -.05f, 0, .05f, 0, 0, .10f, .04f, 2, 1.4f, .7f, 0x3a7aa8, 0xd8f4ff}, {.14f, 1, 0, 0, .08f, 1, 0, 0, 0, .8f, 1.3f, 0, 0x5a3cb0, 0xc8b0ff},
  {.22f, 1.3f, .18f, 0, 0, .22f, 0, 0, 0, .85f, .8f, .2f, 0x0c8878, 0x9cf4dc}, {.07f, .6f, 0, 0, 0, 0, 0, 0, .14f, .8f, .16f, 0, 0x3c5a8c, 0x90a8c8}, {.36f, 1.2f, .45f, .40f, 0, 0, .15f, 0, -.05f, 1.25f, 1.3f, 0, 0xe88c14, 0xfff2b0}, {.16f, .9f, .16f, 0, 0, 0, .25f, 0, .05f, .75f, .45f, .25f, 0x7a48b8, 0xecc4f0},
  {.03f, 1, -.12f, 0, .10f, 0, 0, 0, .08f, .9f, .3f, .3f, 0x9a3430, 0xd88878}, {.26f, 1.4f, .10f, .24f, 0, 0, .35f, 0, 0, 1.1f, 1.4f, 0, 0xe06018, 0xffd890},
};
// ---- armonie: due toni della stessa famiglia scelti dall'utente. Ogni emozione li scalda, li raffredda, li spegne o li accende un poco, senza uscirne
static void inHsv(uint32_t c, float *h) { float r = (c >> 16 & 255) / 255.f, g = (c >> 8 & 255) / 255.f, b = (c & 255) / 255.f, M1 = fmaxf(r, fmaxf(g, b)), d = M1 - fminf(r, fminf(g, b)); h[2] = M1; h[1] = M1 > 0 ? d / M1 : 0; h[0] = d < 1e-4f ? 0 : M1 == r ? 60 * (g - b) / d : M1 == g ? 120 + 60 * (b - r) / d : 240 + 60 * (r - g) / d; if (h[0] < 0) h[0] += 360; }
static uint32_t daHsv(float h, float s, float v) { h = fmodf(h + 720, 360) / 60; int i = (int)h; float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f)), r = i == 0 || i == 5 ? v : i == 1 ? q : i == 4 ? t : p, g = i == 1 || i == 2 ? v : i == 0 ? t : i == 3 ? q : p, b = i == 3 || i == 4 ? v : i == 2 ? t : i == 5 ? q : p; return (uint32_t)(r * 255) << 16 | (uint32_t)(g * 255) << 8 | (uint32_t)(b * 255); }
static void toniDi(int e, uint32_t &p, uint32_t &a) {
  p = tonP; a = tonA; if (e == NEUTRO) return; float P[3], A[3], O[3], C[3]; inHsv(p, P); inHsv(a, A); inHsv(CAM[e].c0, O); inHsv(CAM[e].c1, C);
  float d = fmodf(O[0] - P[0] + 540, 360) - 180, g = clampf(d * .3f, -15, 15), ks = clampf(O[1] / .85f, .6f, 1.12f), kv = clampf(O[2] / .84f, .72f, 1.14f);
  p = daHsv(P[0] + g, fminf(1, P[1] * ks), fminf(1, P[2] * kv)); a = daHsv(A[0] + g * .8f, fminf(1, A[1] * mix(1, ks, .6f)), fminf(1, A[2] * clampf(C[2], .74f, 1)));
}
static Campo K = {0, 1, 0, 0, 0, 0, 0, 0, 0, 0, .5f, 0, 0, 0}; static float cT = 0, cR[6] = {20, 80, 200, 143, 212, 255}, cOnda = 9, cX = 0, cB = 0, cAsc = 0; static int cEmo = -1;
static void rumoreNasce() { static bool f = false; if (f) return; f = true; for (int i = 0; i < 4096; i++) RU[i] = (uint8_t)(caso(i * 3 + 1) * 255); }
// ---- forma della plancia per ogni emozione. ap apertura delle lame esterne, sp spezzate, inc anelli inclinati come un giroscopio, a3 a6 a12 bordo che oscilla, ondula, si fa a denti,
// es anelli che si allontanano o si stringono, ra raggi, co cornice, nu nucleo, sq schiacciati, ca cadono in basso, sc scansione, gi lame che ruotano, vi velocità, pu cerchi che escono
struct Plan { float ap, sp, inc, a3, a6, a12, es, ra, co, nu, sq, ca, sc, gi, vi, pu; };
static const Plan PLA[NEMO] = {
  {.46f, 0, .10f, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, .7f, 0}, {.64f, 0, .06f, 0, .036f, 0, .22f, .45f, .4f, 1.25f, 0, -.12f, 0, .25f, 1.2f, .3f}, {.26f, 0, .42f, 0, 0, 0, .15f, 0, .2f, 1.1f, 0, 0, 1, 0, .9f, 0}, {.80f, 0, 0, .02f, 0, 0, -.35f, 0, -.1f, .7f, .10f, .85f, 0, 0, .22f, 0},
  {.62f, 1, 0, 0, 0, .085f, .12f, 0, -1, 1.2f, 0, 0, 0, .7f, 2.4f, 0}, {.17f, 0, 0, 0, 0, 0, 1, .55f, 1, 1.9f, 0, 0, 0, 0, .8f, 1}, {.92f, 0, 0, 0, 0, 0, -.25f, 0, 0, .6f, .52f, .25f, 0, 0, .2f, 0}, {.32f, 0, .68f, 0, 0, 0, 0, 0, 0, .9f, 0, 0, 0, .2f, .9f, 0},
  {.40f, .35f, .50f, .085f, 0, 0, .05f, 0, 0, .9f, 0, 0, 0, -.5f, 1, 0}, {.74f, 0, .08f, 0, .025f, 0, .05f, 0, .3f, 1.5f, 0, 0, 0, 0, .6f, .9f}, {.97f, .5f, 0, 0, 0, .025f, -1, 0, -.8f, .55f, 0, 0, 0, 0, 1.8f, 0}, {.38f, .6f, .60f, .12f, 0, 0, .1f, 0, 0, .8f, 0, 0, 0, 1, 1.5f, 0},
  {.30f, 0, .20f, 0, 0, 0, 0, 0, -.2f, 1, .34f, 0, .8f, 0, .7f, 0}, {.50f, 0, 0, 0, 0, 0, -.12f, 0, 0, .7f, .30f, .45f, 0, 0, .12f, 0}, {.44f, 0, .12f, 0, .07f, 0, .65f, 1, 1, 1.6f, 0, -.1f, 0, 1, 2, .7f}, {.78f, 0, .10f, .02f, .035f, 0, -.05f, 0, .1f, 1.2f, 0, .3f, 0, 0, .5f, .5f},
  {.97f, .25f, 0, 0, 0, .02f, -.45f, 0, -.6f, .7f, .12f, 0, 0, 0, .3f, 0}, {.56f, 0, .10f, .03f, .07f, 0, .35f, .7f, .6f, 1.3f, 0, 0, 0, -.8f, 1.6f, .4f},
};
static Plan PL = PLA[0]; static float plV[16] = {0}, pG = 0, pR = 0, pI = 0, pS = 0, pF = 0;
static void planciaAvanti(float dt) { // molle: arrivano svelte, passano appena oltre e si fermano
  Plan o = PLA[emo]; if (dorme) { o = PLA[ASSONNATO]; o.ap = 1; o.sq = .62f + .05f * sinf((float)fmod(now / 1000, 4096) * 1.25f); o.vi = .1f; } else if (vista == V_PENSA) { o = PLA[PENSIEROSO]; o.inc = .85f; o.vi = 1.5f; o.gi = .4f; o.pu = 0; } else if (vista == V_ASCOLTA) { o = PLA[NEUTRO]; o.ap = .26f; o.es = .35f; o.inc = 0; o.co = .6f; }
  float *a = &PL.ap, *b = &o.ap; int n = (int)(dt / 12) + 1; float h = fminf(dt, 400) / n / 1000; for (int k = 0; k < n; k++) for (int i = 0; i < 16; i++) { plV[i] += ((b[i] - a[i]) * 90 - plV[i] * 11.5f) * h; a[i] += plV[i] * h; }
  float s = dt / 1000, f = 1 - fminf(1, fabsf(PL.gi) * 2.5f), v = PL.vi * (.8f + .4f * energia) + livOut * .8f; pR = fmodf(pR + s * v, PI2 * 100); pI = fmodf(pI + s * (.5f + v * .6f), PI2 * 100); pS = fmodf(pS + s * 1.9f, PI2); pF = fmodf(pF + s * (.35f + PL.vi * .35f), 4096);
  pG += s * PL.gi * 1.5f; pG -= floorf(pG / PI2 + .5f) * PI2; pG -= (pG - floorf(pG / (PI2 / 2) + .5f) * (PI2 / 2)) * f * (1 - expf(-s * 5)); // le lame tornano ai lati quando smettono di girare
}
static void campoAvanti(float dt) {
  if (stile == 12) planciaAvanti(dt);
  if (stile < 9) return; rumoreNasce(); Campo o = CAM[emo]; float s = dt / 1000, t = (float)fmod(now / 1000, 4096); o.on *= .8f + .4f * energia; o.lu *= .78f + .3f * energia + umore * .15f; o.gi -= umore * .05f;
  if (dorme) { o = CAM[ASSONNATO]; o.lu = .85f + .35f * sinf(t * 1.25f); o.on = .05f; o.gi = .12f - .05f * sinf(t * 1.25f); } else if (vista == V_PENSA) { o.sp = .8f; o.on = .06f; o.pk = 0; o.lu = 1; o.ve = 1.1f; } else if (vista == V_ASCOLTA) { o.on = .05f; o.pk = o.an = o.sp = 0; o.lu = .8f; }
  if (emo != cEmo) { cEmo = emo; cOnda = 0; } cOnda = fminf(9, cOnda + s); // a ogni cambio parte un solo cerchio dal centro, poi si calma
  float *a = &K.on, *b = &o.on; for (int i = 0; i < 12; i++) { bool su = fabsf(b[i]) > fabsf(a[i]); a[i] = mix(a[i], b[i], 1 - expf(-s * (su ? 6.5f : 2.6f))); } K.pk = K.pk + 0; // sale in fretta, scende piano
  if (tono) toniDi(dorme ? ASSONNATO : emo, o.c0, o.c1);
  float q = 1 - expf(-s * 3.5f); for (int i = 0; i < 6; i++) { uint32_t c = i < 3 ? o.c0 : o.c1; cR[i] = mix(cR[i], (float)(c >> (16 - 8 * (i % 3)) & 255), q); }
  cAsc = mix(cAsc, vista == V_ASCOLTA ? 1 : 0, 1 - expf(-s * 6)); cT = fmodf(cT + s * K.ve, 2048); cX = mix(cX, F.x * .028f, 1 - expf(-s * 3)); cB = powf(fmaxf(0, sinf(t * 4.6f)), 6) + .55f * powf(fmaxf(0, sinf(t * 4.6f - .85f)), 8);
}
// il rilievo è uno solo: campo, onda e sfera lo portano su forme diverse. an: il cerchio che passa, gv: la cresta del vortice
static float rilievo(float x, float z, int seme, float r, float rx, float rz, float &an, float &gv) {
  float h = K.on * (.62f * sinf(x * 1.05f * K.fr + cT * 1.3f + .5f * sinf(z * .7f)) + .38f * sinf(z * 1.5f * K.fr - cT * .9f + x * .55f)) - K.gi; h += (K.pk + K.ba * cB) * expf(-r * r * 1.5f); if (fabsf(K.an) > .005f) h += K.an * cosf(r * 3.4f - TT * 4.2f) * expf(-r * .42f) * fminf(1, r * 1.4f);
  if (K.ja > .01f) { float a = (x * .62f + z * .30f - cT * .42f), b = ru(x * .8f + 31 - cT * .3f, z * .8f + 12); a = 1 - fabsf(2 * (a - floorf(a)) - 1); h += K.ja * (a * a * a * (.45f + .75f * b) - .12f + .05f * sinf(TT * 23 + x * 5) * a); }
  gv = 0; if (K.sp > .01f) { gv = sinf(2 * ang(rz, rx) + r * 1.9f - cT * 3.2f) * fminf(1, r) * expf(-r * r * .035f); h += K.sp * .34f * gv; } if (K.tr > .003f) h += K.tr * sinf(TT * 43 + seme * 2.1f);
  float d = (r - cOnda * 4.4f) * 1.5f; an = d > -3 && d < 3 ? expf(-d * d - cOnda * 1.15f) : 0; h += an * .42f; if (livOut > .02f) h += livOut * .62f * sinf(r * 3.3f - TT * 15) * expf(-r * .28f) * fminf(1, r + .3f);
  if (cAsc > .02f) { float p = r * 6.5f; int j = (int)p; if (j < 38) h += mix(storia[j], storia[j + 1], p - j) * .95f * cAsc * expf(-z * z * .05f); } return h;
}
static float luceCampo() { return K.lu * (1 - .22f * batte) * (now < occhioDaFino[0] || now < occhioDaFino[1] ? .4f : 1); }
static void pallino(float X, float Y, float ra, float h, float r, float lon, float lu, float an, float gv) { // più è alto, più è acceso
  if (X < -8 || X > 328 || Y < -8 || Y > 178) return; float al = clampf(.5f + h * 1.05f, 0, 1.35f), rac = mix(1, expf(-r * r * .30f), clampf(K.ra, 0, 1)), v = (.24f + 1.02f * al * al) * lu * lon * rac + (an * .45f + livOut * .12f + (gv > .6f ? (gv - .6f) * K.sp * .8f : 0)) * fminf(1, lon * 1.3f);
  ra *= .030f + .019f * al; v = clampf(v, .03f, 1.15f); disco(X, Y, ra, fminf(1, v), v > .42f ? ra * 1.5f + 3.5f * (v - .42f) : 0); if (v > .5f && ra > 1.6f) disco(X - ra * .28f, Y - ra * .32f, ra * .34f, (v - .5f) * .9f, 0); // il riflesso li fa sembrare solidi
}
static void sCampo() { // un tappeto in prospettiva
  const float cy = 3.05f, cz = 6.5f, ln = lun(cy + .1f, cz + .25f), zy = -(cy + .1f) / ln, zz = -(cz + .25f) / ln, fo = 338; float lu = luceCampo(), an, gv;
  for (int k = 0; k < 33; k++) { float z = -5.2f + k * .245f, dz = z - cz, met = (160 + 14) / fo * (dz * zz - cy * zy) + .3f; int n = (int)(met / .225f) + 1; for (int i = -n; i <= n; i++) {
    float x = i * .225f + (k & 1 ? .1125f : 0), rx = x - cX, rz = z * 1.05f + .35f, r = lun(rx, rz), h = rilievo(x, z, i + k * 7, r, rx, rz, an, gv), dy = h - cy, P = dy * zy + dz * zz; if (P < 1) continue;
    pallino(160 + x / P * fo, 85 - (dy * -zz + dz * zy) / P * fo, fo / P, h, r, clampf(1.24f - P * .070f, .2f, 1), lu, an, gv);
  } }
}
static void sOnda() { // un nastro visto di lato, che si torce mentre scorre
  float lu = luceCampo(), an, gv, for2 = 1 + .25f * clampf(K.on * 2, 0, 1);
  for (int k = 0; k < 13; k++) { float s = k / 6.f - 1; for (int i = -30; i <= 30; i++) {
    float x = i * .127f + (k & 1 ? .0635f : 0), bo = clampf((3.95f - fabsf(x)) * 1.1f, 0, 1), rx = x - cX, rz = s * .55f, r = lun(rx, rz), h = rilievo(x, s * .9f, i + k * 7, r, rx, rz, an, gv), tw = .75f + .62f * sinf(x * .52f + cT * .32f) + .25f * sinf(x * 1.1f - cT * .21f) + K.sp * .9f * sinf(x * .9f - cT * 1.1f), hh2 = h * 1.12f * for2, y = hh2 / (1 + fabsf(hh2) * .42f) + s * .62f * sinf(tw), z = s * .95f * cosf(tw) + .25f * h, P = 5.2f - z;
    pallino(160 + x / P * 232, 90 - y / P * 300, 250 / P, h + .10f * s * sinf(tw), r, clampf(.95f + z * .42f, .28f, 1.15f) * (.35f + .65f * bo), lu, an, gv);
  } }
}
static void sSfera() { // gli stessi pallini avvolti in un globo: il rilievo spinge verso l'esterno
  enum { N = 640 }; float lu = luceCampo(), an, gv, R = 65 * (1 + .16f * K.pk + .10f * K.on - .55f * K.gi - .46f * K.ra + .05f * livOut), gi = TT * .16f + cT * .10f, c = cosf(gi), s = sinf(gi), cx = 160 + F.x * .32f + (K.tr > .02f ? sinf(TT * 57) * K.tr * 16 : 0), cy = 86 + F.y * .22f + K.gi * 22; const float ct = .84f, st = .54f; // asse inclinato verso chi guarda
  for (int f = 0; f < 2; f++) for (int i = 0; i < N; i++) { float y = 1 - (i + .5f) * 2 / N, q = sqrtf(1 - y * y), a = i * 2.39996323f, ax = cosf(a) * q, az = sinf(a) * q, x = ax * c + az * s, z = az * c - ax * s, Y = y * ct - z * st, Zz = z * ct + y * st; if ((Zz > 0) != (f == 1)) continue; // prima il dietro, poi il davanti
    float po = clampf(Y * .52f + Zz * .85f, -1, 1), t = 1.5708f - atan2f(po, sqrtf(fmaxf(0, 1 - po * po))), px = x, py = Y * .85f - Zz * .52f, l = lun(px, py) + 1e-4f, rx = px / l * t * 1.15f, rz = -py / l * t * 1.15f, h = rilievo(rx, rz, i, t * 1.15f, rx, rz, an, gv), hs = h / (1 + fabsf(h) * .5f), k = 1 + hs * .56f, P = 1 / (1.22f - .22f * Zz * k);
    pallino(cx + x * k * R * P, cy - Y * k * R * P, 60 * P * R / 65, h, t * .85f, Zz > 0 ? .55f + .55f * Zz : .13f + .12f * (1 + Zz), lu, an * .9f, gv);
  }
}
// ---- plancia: anelli al centro e strumenti ai lati. Gli strumenti mostrano dati veri: umore, energia, confidenza, voce, testa
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void quadrante(float x, float y, float v, const char *n, float lu) {
  arco(x, y, 12.5f, 1, 0, 7, .26f * lu); arco(x, y, 12.5f, 3.2f, -PI2 / 4, -PI2 / 4 + PI2 * clampf(v, .02f, 1), .82f * lu, 3); arco(x, y, 17, 1, .5f + cT * .25f, 1.9f + cT * .25f, .4f * lu); arco(x, y, 17, 1, .5f + PI2 / 2 + cT * .25f, 1.9f + PI2 / 2 + cT * .25f, .4f * lu); scritta(n, x, y + 4.6f, 13, .8f * lu, 1);
}
// un anello deformabile in una sola passata: schiacciato (k, lungo ax), con il bordo mosso, diviso in N tratti
static inline float arcoT(float y, float x) { // atan2 svelta, errore sotto 0,002
  float ax = fabsf(x), ay = fabsf(y), m = ax > ay ? ax : ay, t = m < 1e-6f ? 0 : (ax > ay ? ay : ax) / m, q = t * t, r = ((-.0464964749f * q + .15931422f) * q - .327622764f) * q * t + t; if (ay > ax) r = 1.57079637f - r; if (x < 0) r = 3.14159274f - r; return y < 0 ? -r : r; }
static inline float senT(float a) { a *= .159154943f; a -= floorf(a + .5f); a = a * (8 - 16 * fabsf(a)); return a * (.775f + .225f * fabsf(a)); }
struct Bordo { float a3, a6, a12, f; };
static void anello(float cx, float cy, float R, float w, float k, float ax, Bordo o, int N, float pieno, float rot, float v, float al = 0) {
  if (R < 1 || pieno <= .01f || v < .02f) return; float am = fabsf(o.a3) + fabsf(o.a6) + fabsf(o.a12), h = w / 2, ca = cosf(ax), sa = sinf(ax), B = R * (1 + am) + h, fas = R * am + (h + al + 1.5f) / k, pas = PI2 / N, mez = pas * fminf(pieno, 1) / 2, pen = 1 / sqrtf(1 + 9 * o.a3 * o.a3 * .5f + 36 * o.a6 * o.a6 * .5f + 60 * o.a12 * o.a12); bool tutto = pieno >= .995f, mosso = am > .002f; const float f3 = o.f * 2.3f, f6 = o.f * 3.1f;
  const float niente = al + .5f; // fuori: «niente» non salta, di più salta di quanto è sicuro
  forma<true>(cx - B, cy - B, cx + B, cy + B, v, al, [=](float X, float Y) { float dx = X - cx, dy = Y - cy, x = dx * ca + dy * sa, y = (dy * ca - dx * sa) / k, q = sqrtf(x * x + y * y); if (fabsf(q - R) > fas) return niente + (fabsf(q - R) - fas) * k; float gy = y / k, g = q / (sqrtf(x * x + gy * gy) + 1e-3f); if ((fabsf(q - R) - R * am) * g * pen > h + al + 1) return niente; float a = !tutto || mosso ? arcoT(y, x) + ax : 0, T = R;
    if (mosso) { float d = a * 12 / PI2 + o.f; d -= floorf(d); T *= 1 + o.a3 * senT(3 * a + f3) + o.a6 * senT(6 * a - f6) + o.a12 * (d < .16f ? d / .08f - 1 : 1 - (d - .16f) / .42f); }
    float dr = fabsf(q - T) * g * pen; if (tutto) return fminf(dr - h, niente); float m = a - rot; m -= pas * floorf(m / pas + .5f); m = (fabsf(m) - mez) * q * g; return fminf(m > 0 ? lun(m, dr) - h : dr - h, niente); });
}
static float mezzoGiro(float a) { return a - PI2 / 2 * floorf(a / (PI2 / 2) + .5f); }
static void sPlancia() {
  const Plan &p = PL; float lu = clampf(luceCampo(), .2f, 1.08f); static float so = 0; so = mix(so, dorme ? 1.f : 0.f, .06f); float la = lu * (1 - .5f * so), sq = clampf(1 - p.sq, .3f, 1), es = clampf(p.es, -1.1f, 1.25f), sp = clampf(p.sp, 0, 1.1f), ra = fmaxf(0, p.ra), bat = K.ba * cB, res = .025f * sinf(TT * 1.5f);
  float cx = 160 + sinf(TT * 57) * K.tr * 26, cy = 85 + sinf(TT * 49) * K.tr * 16, px = clampf(F.x, -40, 40), py = clampf(F.y, -26, 26), S = 1 + res + .10f * bat + .05f * livOut;
  // cornice: si allarga quando è aperto, si chiude quando è teso
  float q = -7 * clampf(p.co, -1.2f, 1.2f); for (int k = -1; k <= 1; k += 2) { float y0 = 85 + k * (75 - fmaxf(q, -5) * .6f), y1 = y0 + k * 4, sl = fmaxf(-5, 4 * q), cor = 36 + 14 * sinf(pI * .5f + k);
    linea(60 + sl, y0, 112, y0, 1.2f, .5f * la); linea(112, y0, 122, y1, 1.2f, .5f * la); linea(122, y1, 198, y1, 1.2f, .5f * la); linea(198, y1, 208, y0, 1.2f, .5f * la); linea(208, y0, 260 - sl, y0, 1.2f, .5f * la); if (k < 0) linea(62 + sl, y0, 62 + sl + cor, y0, 3.4f, .85f * la, 4); else linea(258 - sl - cor, y0, 258 - sl, y0, 3.4f, .85f * la, 4);
    float x0 = 160 + k * (87 - q), x1 = 160 + k * (73 - q), ap = 11 + 6 * p.co + 8 * livOut; linea(x1, 30, x0, 44, 1.2f, .55f * la); linea(x0, 44, x0, 126, 1.2f, .55f * la); linea(x0, 126, x1, 140, 1.2f, .55f * la); linea(x0, 85 - ap, x0, 85 + ap, 3.2f, .8f * la, 4); }
  // raggi di ogni anello, dal più esterno; quando è triste scivolano tutti verso il basso, uno dentro l'altro
  float R0 = fminf(77, (61 + 15 * es) * S), R1 = (47 + 9 * es) * S, R2 = (37 + 5.5f * es) * S, R3 = (26.5f + 1.5f * es) * S; if (es < 0) { R0 = (61 + 21 * es) * S; R1 = (47 + 14 * es) * S; R2 = (37 + 9.5f * es) * S; R3 = (26.5f + 5 * es) * S; }
  float y00 = cy + fmaxf(0, p.ca) * 11; auto ox = [&](float d) { return cx + px * d; }; auto oy = [&](float d, float r) { return y00 + py * d + p.ca * (R0 - r) * .62f * (p.ca > 0 ? sq : .5f); };
  auto kk = [&](int i) { return sq * clampf(1 - p.inc * (.62f + .22f * sinf(pI * (.7f + .23f * i) + i * 2.1f)), .16f, 1); }; auto as = [&](int i) { return p.inc > .02f ? mezzoGiro(pI * (i & 1 ? -.42f : .34f) + i * 1.9f) * fminf(1, p.inc * 9) : 0.f; };
  Bordo bo = {p.a3, p.a6, p.a12, pF}, b1 = {p.a3 * 1.3f, p.a6 * 1.25f, p.a12 * .8f, bo.f + .4f}, b2 = {-p.a3 * 1.2f, p.a6 * .9f, -p.a12 * .7f, bo.f * .8f}, b3 = {p.a3, 0, p.a12 * 1.2f, -bo.f};
  // 1. le due lame esterne
  { float ap = clampf(p.ap, .05f, 1), k0 = sq * (1 - .10f * p.inc); Bordo b0 = {p.a3 * .7f, p.a6 * .8f, p.a12 * .35f, bo.f}; if (sp < .04f) anello(cx, y00, R0, 5.2f - 1.6f * so, k0, 0, b0, 2, ap, pG, .92f * la, 5);
    else for (int d = 0; d < 2; d++) for (int i = 0; i < 5; i++) { float pa = PI2 / 2 * ap / 5, a = pG + d * PI2 / 2 + (i - 2) * pa, j = sp * (11 * ru(i * 1.7f + d * 5 + TT * 5, 3) - 3), rr = fminf(80, R0 + j); arco(cx + cosf(a) * (rr - R0), y00 + sinf(a) * (rr - R0) * k0, R0, 5.2f, a - pa * (.40f - .10f * sp), a + pa * (.40f - .10f * sp), .92f * la, 4); }
    anello(cx, y00, R0 + 6, 1.1f, k0, 0, b0, 2, fminf(1, ap * 1.25f), pG, .5f * la); }
  anello(ox(.03f), oy(.03f, R0 - 6), R0 - 6.5f, 1.2f, kk(0), as(0), bo, 2, .62f, -pR * .5f, .5f * la); anello(ox(.03f), oy(.03f, R0 - 6), R0 - 6.5f, 3, kk(0), as(0), bo, 2, .16f, -pR * .5f + 1.5f, .65f * la, 3);
  // 2. la corona di tacche: ascolta, parla e fa i raggi della gioia
  { float r = R1, x = ox(.06f), y = oy(.06f, R1); if (ra < .03f && cAsc < .03f && livOut < .02f && p.inc > .16f) anello(x, y, r, 4, kk(1), as(1), b1, 48, .16f, pR * .2f, .55f * la);
    else for (int i = 0; i < 48; i++) { float a = i * PI2 / 48 + pR * .2f, m = fabsf(i % 24 - 12.f) / 12, on = onda(pR * 2.2f - i * PI2 / 48 * 4), h = cAsc * storia[clampi((int)(m * 20), 0, 38)] * 17 + livOut * 12 * onda(TT * 12 + i * 2.3f) + ra * 13 * on * on * (i % 2 ? .55f : 1), rr = r * (1 + p.a6 * sinf(6 * a - bo.f * 3.1f) + p.a3 * sinf(3 * a + bo.f * 2.3f)), c = cosf(a), z = sinf(a) * sq, r0 = rr - 2 - h * .2f, r1 = rr + (i % 6 ? 1.5f : 4) + h; linea(x + c * r0, y + z * r0, x + c * r1, y + z * r1, 1.4f, fminf(1, (i % 6 ? .42f : .75f) + h * .06f) * la); } }
  // 3 e 4. gli anelli interni: si inclinano, ondulano o si fanno a denti
  { float x = ox(.12f), y = oy(.12f, R2), pi = clampf(.44f - .10f * sp + .16f * p.nu * .5f, .2f, .8f); anello(x, y, R2, 4.2f, kk(2), as(2), b2, 3, pi, pR * .9f, .82f * la, 4); anello(x, y, R2, 1, kk(2), as(2), b2, 3, .92f - pi, pR * .9f + PI2 / 6, .45f * la); }
  { float x = ox(.18f), y = oy(.18f, R3); anello(x, y, R3, 1.2f, kk(3), as(3), b3, 1, 1, 0, .5f * la); anello(x, y, R3 - 4, 2.4f, kk(3), as(3), b3, 2, .3f + .2f * p.inc, -pR * 1.5f, .78f * la, 3); for (int i = 0; i < 4; i++) { float a = i * PI2 / 4 + PI2 / 8 + pR * .3f, k = R3 + 4 + 2 * sinf(cT * 1.5f) + 3 * ra; disco(x + cosf(a) * k, y + sinf(a) * k * sq, 1.4f, .85f * la); } }
  // nucleo
  { float x = ox(.24f), y = oy(.24f, 12), b = clampf(p.nu + bat * .9f + livOut * .7f + 2 * res, .3f, 2.4f), r = 6.5f + 5.2f * b; Bordo bn = {p.a3, p.a6 * 1.4f, p.a12 * 1.5f, bo.f * 1.6f}; anello(x, y, r, 1.6f, fmaxf(sq, .5f), 0, bn, 1, 1, 0, .88f * la, 4); disco(x, y, r * (.36f + .12f * b), clampf(.75f + .2f * b, 0, 1) * la, 6 + 7 * b); }
  // scansione, quando cerca di capire
  if (p.sc > .04f) { for (int i = 0; i < 12; i++) raggio(cx, y00, R3 + 3, R0 - 9, pS - i * .055f, i ? 2.6f : 1.6f, p.sc * (i ? .20f * (1 - i / 12.f) : .9f) * la, i ? 0 : 4); }
  if (cOnda < 2.2f) { float e = 1 - cOnda / 2.2f, r = 14 + cOnda * 70; if (r < 96) anello(cx, y00, r, 1.8f, sq, 0, bo, 1, 1, 0, .9f * e * e * la, 5); } // il cerchio che parte a ogni cambio
  if (p.pu > .04f) for (int i = 0; i < 2; i++) { float f = fmodf(TT * .68f + i * .5f, 1); anello(cx, y00, 16 + f * 66, 1.4f, sq, 0, bo, 1, 1, 0, clampf(p.pu, 0, 1) * .75f * (1 - f) * sinf(fminf(1, f * 5) * 1.5708f) * la); }
  // strumenti
  quadrante(27, 49, .5f + .5f * umore, "U", la); quadrante(27, 91, energia, "E", la); quadrante(27, 133, affetto, "C", la);
  if (!timerB) { angolari(268, 28, 314, 66, 8, 1.2f, .6f * la); for (int i = 0; i < 8; i++) { float h = 3 + 25 * fmaxf(cAsc * storia[clampi(i * 2, 0, 38)], livOut * onda(TT * 11 + i * 2.7f)); linea(273.5f + i * 5, 61, 273.5f + i * 5, 61 - h, 3, (.42f + h * .02f) * la); } }
  { float x = 291, y = 108, gx = clampf(gira / 90, -1, 1) * 14, gy = -clampf(incl / 30, -1, 1) * 11; arco(x, y, 19, 1.1f, 0, 7, .5f * la); arco(x, y, 10, 1, 0, 7, .28f * la); for (int i = 0; i < 4; i++) raggio(x, y, 14, 23, i * PI2 / 4, 1.2f, .55f * la); disco(x + gx, y + gy, 2.6f, .95f * la, 6); }
  linea(268, 146, 314, 146, 1, .35f * la); { float w = 14, x = 268 + (46 - w) * (.5f - .5f * cosf(pI * .7f)); linea(x, 146, x + w, 146, 3, .8f * la, 4); }
}
static void vMente(float u, int modo) { // pensare, ascoltare e dormire cambiano la nebulosa, non la pagina
  velo = liscio(u); stile == 6 ? sNebulosa() : stile == 7 ? sIride() : stile == 8 ? sBuco() : stile == 9 ? sCampo() : stile == 10 ? sOnda() : stile == 11 ? sSfera() : sPlancia(); if ((modo == V_SONNO || stile == 12) && hh >= 0) { char b[8]; snprintf(b, sizeof b, "%d:%02d", hh % 100, mm % 100); scritta(b, 8, 21, 16, (modo == V_SONNO ? .32f : .42f) * u); }
}

// ---------------------------------------------------------------- viste: ogni funzione ha la sua scena
static void vOcchi(float u) {
  float e = liscio(u), tr = emo == SPAVENTATO ? sinf(TT * 55) * 1.6f : 0, an = F.piega * .0174533f; CS = cosf(an); SN = sinf(an); CX = 160 + F.x * .8f + tr; CY = 85 + F.y * .7f - livOut * 2;
  for (int i = 0; i < 2; i++) { float ch = now < occhioDaFino[i] ? .93f : 0; ap[i] = fmaxf(.03f, F.o * (1 + (i ? 1 : -1) * F.a) * (1 - fmaxf(batte * .95f, ch)) * e); }
  velo = fminf(1, u * 1.6f); stile == 0 ? sFessure() : stile == 1 ? sOttiche() : stile == 2 ? sVisore() : stile == 3 ? sNucleo() : stile == 4 ? sMatrice() : stile == 5 ? sPrima() : stile == 6 ? sNebulosa() : stile == 7 ? sIride() : stile == 8 ? sBuco() : stile == 9 ? sCampo() : stile == 10 ? sOnda() : stile == 11 ? sSfera() : sPlancia();
}
static void tempo(char *b, size_t n, int s) { if (s >= 3600) snprintf(b, n, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); else if (s >= 60) snprintf(b, n, "%d:%02d", s / 60, s % 60); else snprintf(b, n, "%d", s); }
static void nomeLato(const char *n, float x, float y, float v, int al) { float l = larg(n, nullptr, 16); scritta(n, x, y, l > 74 ? fmaxf(9, 16 * 74 / l) : 16, v, al); } // i nomi lunghi si stringono
static void vTimer(float u) { // cerchio che va a compimento
  float e = liscio(u), p = timerB ? clampf((float)((now - timerA) / (timerB - timerA)), 0, 1) : 1, rs2 = timerB ? (float)((timerB - now) / 1000) : 0; int s = (int)ceilf(rs2); float fr = s - rs2, ult = s <= 10 ? 1 - liscio(fr * 1.6f) : 0; char b[16];
  arco(160, 85, 63, 1.2f, -PI2 / 4, -PI2 / 4 + PI2 * e, .28f); for (int i = 0; i < 60; i++) { float q = i / 60.f; if (q > e) break; raggio(160, 85, 71, 71 + (i % 5 ? 4 : 8) * e, q * PI2 - PI2 / 4, 1.3f, q <= p ? .95f : .25f); }
  float fa = -PI2 / 4 + PI2 * p * e; arco(160, 85, 63, 6 + ult * 2, -PI2 / 4, fa, .95f, 9 + ult * 5); disco(160 + 63 * cosf(fa), 85 + 63 * sinf(fa), 5 + ult * 2, 1, 14);
  bool altri = tAltri[0].b > now || tAltri[1].b > now;
  if (altri) for (int i = 0; i < 2; i++) { if (tAltri[i].b <= now) continue; float R = 53 - i * 7, q = clampf((float)((now - tAltri[i].a) / (tAltri[i].b - tAltri[i].a)), 0, 1); arco(160, 85, R, 1, 0, 7, .22f * e); arco(160, 85, R, 3, -PI2 / 4, -PI2 / 4 + PI2 * q * e, .7f, 4); }
  else for (int i = 0; i < 3; i++) { float q = -TT * .5f + i * PI2 / 3; arco(160, 85, 52, 1.2f, q, q + 1.3f * e, .4f); }
  if (ult > 0) arco(160, 85, 63 + fr * 26, 1.2f, 0, 7, (1 - fr) * .4f);
  tempo(b, sizeof b, s); float sz = (s >= 3600 ? 23 : s >= 60 ? 36 : 52) * (altri ? .74f : 1); scritta(b, 160, 85 + sz * .35f, sz * (1 + ult * .1f), e, 1);
  velo = e; linea(8, 85, 8 + 66 * e, 85, 1, .3f); linea(312, 85, 312 - 66 * e, 85, 1, .3f); nomeLato(*tNome ? tNome : "TIMER", 8, 78, .85f, 0); tempo(b, sizeof b, (int)((timerB - timerA) / 1000 + .5)); scritta(b, 8, 103, 16, .5f); if (!altri) { snprintf(b, sizeof b, "%d%%", (int)(p * 100)); scritta(b, 312, 78, 16, .85f, 2); return; }
  for (int i = 0, k = 0; i < 2; i++) { if (tAltri[i].b <= now) continue; float y = k++ ? 103 : 60; nomeLato(*tAltri[i].n ? tAltri[i].n : "TIMER", 312, y, .85f, 2); tempo(b, sizeof b, (int)ceil((tAltri[i].b - now) / 1000)); scritta(b, 312, y + 18, 16, .5f, 2); }
}
static void vFine(float u) { float t = (float)((now - vDa) / 1000), l = .55f + .45f * cosf(t * 9); arco(160, 85, 63, 7, 0, 7, .5f + .5f * l, 12); for (int i = 0; i < 4; i++) { float q = fmodf(t * .8f + i * .25f, 1); arco(160, 85, 63 + q * 120, 1.6f, 0, 7, (1 - q) * .6f * u); } const char *n = *tFine ? tFine : "TEMPO"; float g = larg(n, nullptr, 26), z = g > 104 ? 26 * 104 / g : 26; scritta(n, 160, 85 + z * .35f, z * (1 + .04f * l), .55f + .45f * l, 1); }
static void vOra(float u) { // ore, minuti e la scala dei secondi
  char b[8]; float e = liscio(u), sf = ss + (float)(now - oraDa) / 1000; sf = fmodf(sf, 60); char o[8]; snprintf(o, sizeof o, "%d", hh < 0 ? 0 : hh); snprintf(b, sizeof b, "%02d", mm); float X = 160 + (larg(o, nullptr, 74) - larg(b, nullptr, 74)) / 2; scritta(o, X - 13, 98 + 12 * (1 - e), 74, e, 2); scritta(b, X + 13, 98 - 12 * (1 - e), 74, e, 0); float l = .35f + .65f * liscio(2 - fmodf(sf, 1) * 2); disco(X, 58, 3.2f, l * e, 7); disco(X, 84, 3.2f, l * e, 7);
  for (int i = 0; i <= 60; i++) { if (i > 60 * e) break; bool m = i % 5 == 0; linea(25 + i * 4.5f, 136 - (m ? 7 : 3), 25 + i * 4.5f, 138, 1.4f, i <= sf ? .95f : .25f); } float x = 25 + sf * 4.5f; linea(25, 144, 25 + (x - 25) * e, 144, 2, .8f, 6); disco(x, 144, 3, e, 10); velo = e; angolari(6, 8, 314, 162, 12, 1.2f, .35f);
}
static void vTesto(float u) { // il messaggio si decifra
  float t = (float)((now - vDa) / 1000), e = liscio(u); static const float SZ[] = {40, 32, 26, 21, 17}; int L = 0; const char *ini[8], *fin[8]; float sz = 17;
  for (int k = 0; k < 5; k++) { sz = SZ[k]; L = 0; const char *p = testo; bool troppo = false; while (*p) { while (*p == ' ') p++; if (!*p) break; if (L >= 8) { troppo = true; break; } const char *a = p, *ult = p; while (*p) { const char *w = p; while (*w && *w != ' ') w++; if (larg(a, w, sz) > 284) { if (ult == a) { ult = w; p = w; troppo = true; } break; } ult = w; p = w; while (*p == ' ') p++; } ini[L] = a; fin[L++] = ult; } if (!troppo && L * sz * 1.2f <= 128) break; }
  int i = 0; float n = t * 34, y0 = 85 - (L - 1) * sz * .6f + sz * .35f; velo = e; for (int k = 0; k < L; k++) i = decifra(ini[k], fin[k], 18, y0 + k * sz * 1.2f, sz, 1, i, n) + 1;
  float d = 8 * (1 - e); angolari(6 + d, 8 + d, 314 - d, 162 - d, 14, 1.4f, .6f); float r = testoFino > testoDa ? clampf((float)((testoFino - now) / (testoFino - testoDa)), 0, 1) : 0; linea(28, 161, 28 + 264 * r, 161, 1.4f, .5f);
}
static void vCuore(float u) { // un cuore che batte, altri piccoli che salgono, e una frase
  float e = liscio(u), t = (float)((now - vDa) / 1000), q = fmodf(t * 1.15f, 1), b = 1 + .13f * expf(-q * 9) + .08f * (q > .22f ? expf(-(q - .22f) * 9) : 0) + livOut * .06f, R = (*testo ? 78 : 104) * b * (.6f + .4f * liscio(t / .5f)), cy = *testo ? 57 : 85;
  auto cuo = [=](float cx, float y0, float r, float v, float al, float vuoto) { forma(cx - r * .75f, y0 - r * .75f, cx + r * .75f, y0 + r * .75f, v, al, [=](float X, float Y) { float d = cuore((X - cx) / r, .55f - (Y - y0) / r) * r; return vuoto > 0 ? fabsf(d) - vuoto : d; }); };
  for (int i = 0; i < 12; i++) { float w = fmodf(t * (.16f + .07f * caso(i * 5 + 1)) + caso(i * 3 + 2), 1), x = 18 + 284 * caso(i * 7 + 3) + 7 * sinf(TT * 1.3f + i), v = sinf(w * 3.1416f) * .5f * e * clampf(fabsf(x - 160) / 60 - .5f, 0, 1); if (v > .02f) cuo(x, (*testo ? 128 : 165) - w * 125, 9 + 9 * caso(i * 11 + 4), v, 2, 0); }
  cuo(160, cy, R, .95f * e, 12, 0); cuo(160, cy, R * 1.22f + 16 * q, .4f * (1 - q) * e, 2, .8f);
  if (*testo) { float sz = 25; const char *m = nullptr; if (larg(testo, nullptr, sz) > 296) { sz = 21; float tot = larg(testo, nullptr, sz), mg = 1e9f; if (tot > 296) { for (const char *p = testo; *p; p++) if (*p == ' ') { float a = larg(testo, p, sz), d = fabsf(tot - 2 * a); if (d < mg) { mg = d; m = p; } } } }
    velo = e * liscio((t - .15f) / .4f); if (m) { float l = fmaxf(larg(testo, m, sz), larg(m + 1, nullptr, sz)); if (l > 300) sz *= 300 / l; scritta(testo, 160, 134, sz, 1, 1, m); scritta(m + 1, 160, 134 + sz * 1.15f, sz, 1, 1); } else scritta(testo, 160, 146, sz, 1, 1); }
}
static void vPensa(float u) { // sfera di punti che ruota
  float e = liscio(u), R = 54 * e, ca = cosf(.42f), sa = sinf(.42f); for (int i = 0; i < 90; i++) { float y = 1 - (i + .5f) / 45, r = sqrtf(1 - y * y), q = i * 2.39996f + TT * 1.1f, x = cosf(q) * r, z = sinf(q) * r, yy = y * ca - z * sa, zz = y * sa + z * ca, k = 1 + .12f * onda(TT * 2.6f + i * .7f), v = .22f + .78f * (zz + 1) / 2; disco(160 + x * R * k, 85 + yy * R * k, .9f + 1.3f * (zz + 1) / 2, v * v); }
  for (int i = 0; i < 2; i++) { float q = TT * (i ? -1.7f : 1.2f); arco(160, 85, 68 + i * 7, 1.5f, q, q + 1.6f * e, .7f, 4); arco(160, 85, 68 + i * 7, 1.5f, q + PI2 / 2, q + PI2 / 2 + (i ? .4f : 1) * e, .35f); } for (int i = 0; i < 3; i++) { float l = onda(TT * 3 + i * 7); velo = e; linea(20, 76 + i * 9.f, 20 + 40 * l, 76 + i * 9.f, 2, .5f); linea(300, 76 + i * 9.f, 300 - 40 * onda(TT * 3 + i * 7 + 40), 76 + i * 9.f, 2, .5f); }
}
static void vAscolta(float u) { // la tua voce, dal centro verso i lati
  float e = liscio(u); for (int i = 0; i < 40; i++) { float h = 2.5f + storia[i] * 96 * (1 - i / 46.f) * (.45f + .55f * caso(i * 7 + (int)(storiaT / 45) - i)), v = (.95f - i * .019f); if (i > 40 * e) break; barra(160 + i * 3.7f, 85, 2.2f, h, 1, v, i < 10 ? 5 : 0); if (i) barra(160 - i * 3.7f, 85, 2.2f, h, 1, v, i < 10 ? 5 : 0); }
  velo = e; angolari(6, 8, 314, 162, 14, 1.4f, .3f + .5f * mic.liv);
}
static void vRadar(float u) { // cerca chi ha davanti, da -90 a +90 gradi
  float e = liscio(u), cx = 160, cy = 146, s = .5f - .5f * cosf(TT * 1.9f), q = -PI2 / 2 + s * PI2 / 2, ve = sinf(TT * 1.9f); for (int i = 1; i <= 3; i++) arco(cx, cy, 42.f * i * e, 1.2f, -PI2 / 2, 0, .3f); for (int i = 0; i <= 18; i++) raggio(cx, cy, 129, 129 + (i % 3 ? 4 : 8), -PI2 / 2 + i * PI2 / 36, 1.3f, .4f * e);
  linea(cx - 136 * e, cy, cx + 136 * e, cy, 1.2f, .4f); for (int i = 0; i < 9; i++) { float a = q - (ve > 0 ? 1 : -1) * i * .035f; if (a > -PI2 / 2 && a < 0) raggio(cx, cy, 6, 126 * e, a, 2, (i ? .3f : .95f) * (1 - i / 9.f), i ? 0 : 6); } disco(cx, cy, 4, 1, 8);
  char b[12]; if (viso.c) { float a = -PI2 / 4 - viso.g * .0174533f, x = cx + 84 * cosf(a), y = cy + 84 * sinf(a), l = fmodf(TT * 1.6f, 1); disco(x, y, 4, 1, 12); arco(x, y, 6 + l * 14, 1.4f, 0, 7, 1 - l); } snprintf(b, sizeof b, "%d°", (int)fabsf(s * 180 - 90)); scritta(b, 312, 24, 18, .8f, 2); scritta(viso.c ? "PRESENTE" : "CERCO", 8, 24, 18, .8f);
}
static void vLuce(float u) { // la lampada: raggi che si aprono o si ritirano
  float t = clampf((float)((now - vDa) / 900), 0, 1), a = luce ? liscio(t) : 1 - liscio(t); disco(160, 85, 11 + 5 * a, .25f + .75f * a, 10 + 26 * a); arco(160, 85, 26, 1.6f, 0, 7, .5f * u); for (int i = 0; i < 36; i++) { float l = a * (i % 3 ? 14 : 30) * (1 + .15f * sinf(TT * 4 + i)); raggio(160, 85, 34, 34 + 3 + l, i * PI2 / 36 + TT * .08f, 1.8f, .25f + .7f * a); } scritta("LUCE", 8, 78, 16, .85f); linea(8, 85, 84, 85, 1, .3f); scritta(luce ? "ACCESA" : "SPENTA", 8, 103, 16, .5f);
}
// ---- schede: una domanda, una grafica
static void entro(const char *s, float x, float y, float sz, float v, int al, float max, const char *fine = nullptr) { float l = larg(s, fine, sz); scritta(s, x, y, l > max ? fmaxf(9, sz * max / l) : sz, v, al, fine); } // si stringe se non ci sta
static const char *pezzo(const char *p, char sep) { while (*p && *p != sep) p++; return p; }
static void cielo(int c, float x, float y, float e) { // icona del tempo, codici WMO
  bool sole = c <= 2, nubi = c >= 2, acqua = (c >= 51 && c <= 67) || (c >= 80 && c <= 82) || c >= 95, neve = (c >= 71 && c <= 77) || c == 85 || c == 86;
  if (sole) { float sx = nubi ? x + 25 : x, sy = nubi ? y - 23 : y, R = nubi ? 10 : 19; disco(sx, sy, R * e, .9f, 14); for (int i = 0; i < 12; i++) raggio(sx, sy, R + 7, R + 7 + (i & 1 ? 5 : 10) * e * (1 + .15f * sinf(TT * 3 + i)), i * PI2 / 12 + TT * .15f, 1.8f, .8f); }
  if (c == 45 || c == 48) { for (int i = 0; i < 5; i++) { float d = 7 * sinf(TT * .9f + i * 1.3f), w = 30 - (i & 1) * 8; linea(x - w * e + d, y - 20 + i * 10, x + w * e + d, y - 20 + i * 10, 3, .75f - i * .08f, 4); } return; }
  if (nubi) { float d = 1.5f * sinf(TT * .8f); forma(x - 36, y - 22, x + 36, y + 16, .85f * e, 6, [=](float X, float Y) { X -= x + d; Y -= y; float a = lun(X + 15, Y - 2) - 13, b = lun(X - 2, Y + 7) - 16, g = lun(X - 20, Y - 3) - 11, h = fmaxf(fabsf(X - 2) - 20, fabsf(Y - 8) - 6.5f); return fabsf(fminf(fminf(a, b), fminf(g, h)) + 1.3f) - 1.3f; }); }
  if (acqua || neve) for (int i = 0; i < 6; i++) { float q = fmodf(TT * (neve ? .45f : 1.3f) + i * .37f, 1), X = x - 22 + i * 9, Y = y + 20 + q * 22, v = (1 - q) * .9f * e; if (neve) disco(X + 3 * sinf(TT * 2 + i), Y, 1.8f, v, 3); else linea(X, Y, X - 2.5f, Y + 7, 1.8f, v, 3); }
  if (c >= 95 && fmodf(TT * .7f, 1) < .22f) { linea(x + 4, y + 14, x - 4, y + 27, 2.6f, 1, 8); linea(x - 4, y + 27, x + 4, y + 27, 2.6f, 1, 8); linea(x + 4, y + 27, x - 3, y + 40, 2.6f, 1, 8); }
}
static void vScheda(float u) {
  float e = liscio(u), t = (float)((now - vDa) / 1000), g = liscio((t - .1f) / 1.1f); const char *T = SK.tipo; char b[64]; velo = e;
  decifra(SK.tit, nullptr, 14, 25, larg(SK.tit, nullptr, 17) > 292 ? 17 * 292 / larg(SK.tit, nullptr, 17) : 17, .8f, 0, t * 30); linea(14, 34, 14 + 292 * g, 34, 1, .3f); linea(14, 34, 14 + 46 * g, 34, 2, .9f, 4);
  if (!strcmp(T, "anello")) { // quanto resta, o quanto è fatto
    float cx = 66, cy = 101, R = 45, fa = -PI2 / 4 + PI2 * SK.p * g; arco(cx, cy, R, 1.2f, 0, 7, .3f); for (int i = 0; i < 48; i++) { float q = i / 48.f; if (q > g) break; raggio(cx, cy, R + 7, R + 7 + (i % 4 ? 3 : 6), q * PI2 - PI2 / 4, 1.3f, q <= SK.p ? .9f : .22f); }
    if (SK.p > .002f) { arco(cx, cy, R, 7, -PI2 / 4, fa, .95f, 9); disco(cx + R * cosf(fa), cy + R * sinf(fa), 5, 1, 12); } for (int i = 0; i < 2; i++) { float q = TT * (i ? -.6f : .5f) + i; arco(cx, cy, R - 10, 1.2f, q, q + 1.3f * g, .35f); }
    snprintf(b, sizeof b, "%d%%", (int)(SK.p * 100 * g + .5f)); scritta(b, cx, cy + 8, 23, 1, 1);
    entro(SK.val, 136, 87, 41, 1, 0, 172); entro(SK.sub, 136, 108, 17, .6f, 0, 172); if (*SK.a) entro(SK.a, 136, 133, 17, .92f * g, 0, 172); if (*SK.b) entro(SK.b, 136, 153, 15, .55f * g, 0, 172);
  } else if (!strcmp(T, "conto")) { // giorni che mancano
    int m = SK.n < 0 ? -SK.n : SK.n; float fe = clampf(t / 1.1f, 0, 1); fe = 1 - (1 - fe) * (1 - fe) * (1 - fe); int v = (int)(m + (1 - fe) * (m > 60 ? m * .5f : 30) + .5f); 
    for (int i = 0; i < 2; i++) for (int k = 0; k < 12; k++) { float q = fmodf(k / 12.f + TT * .12f, 1), X = i ? 306 - q * 88 : 14 + q * 88, l = sinf(q * 3.1416f); linea(X, 98 - 26 * l, X, 98 + 26 * l, 1.6f, .5f * l * g); }
    if (!m) { entro("OGGI", 160, 116, 62, .75f + .25f * sinf(TT * 5), 1, 190); for (int i = 0; i < 3; i++) { float q = fmodf(t * .5f + i / 3.f, 1); arco(160, 96, 30 + q * 130, 1.4f, 0, 7, (1 - q) * .45f); } }
    else { snprintf(b, sizeof b, "%d", v); float sz = m > 999 ? 56 : 72; scritta(b, 160, 112, sz, 1, 1); scritta(m == 1 ? "GIORNO" : "GIORNI", 160, 131, 15, .7f * g, 1); }
    entro(SK.sub, *SK.a ? 14 : 160, 156, 16, .8f * g, *SK.a ? 0 : 1, *SK.a ? 150 : 292); if (*SK.a) entro(SK.a, 306, 156, 14, .5f * g, 2, 132);
  } else if (!strcmp(T, "barre")) {
    if (*SK.val) scritta(SK.val, 306, 25, 17, 1, 2); int n = 0; for (const char *p = SK.v; *p; p++) if (*p == ';') n++; if (*SK.v) n++; if (n > 12) n = 12; float w = 292.f / (n ? n : 1); const char *p = SK.v;
    for (int i = 0; i < n; i++) { const char *f = pezzo(p, ';'), *a = pezzo(p, '|'), *c = a < f ? pezzo(a + 1, '|') : f; float q = c < f ? clampf(strtof(c + 1, nullptr), 0, 1) : 0, k = liscio((t - .15f - i * .06f) / .7f), X = 14 + w * (i + .5f), h = fmaxf(2, 80 * q * k), bw = fminf(26, w * .62f);
      barra(X, 141 - h / 2, bw, h, 2, q > 0 ? .55f + .4f * q : .22f, q >= .999f ? 8 : 0); entro(p, X, 159, 14, .65f, 1, w, a < f ? a : f); if (a < f && c > a + 1) entro(a + 1, X, 136 - h, 13, .9f * k, 1, w, c); p = *f ? f + 1 : f; }
  } else if (!strcmp(T, "lista")) {
    if (*SK.val) scritta(SK.val, 306, 25, 17, 1, 2); int n = 0; for (const char *p = SK.v; *p; p++) if (*p == ';') n++; if (*SK.v) n++; if (n > 5) n = 5; float h = n > 4 ? 24 : 29, y = n < 4 ? 66 : 57; const char *p = SK.v;
    for (int i = 0; i < n; i++) { const char *f = pezzo(p, ';'), *a = pezzo(p, '|'), *c = a < f ? pezzo(a + 1, '|') : f; float q = c < f ? clampf(strtof(c + 1, nullptr), 0, 1) : 0, k = liscio((t - .1f - i * .11f) / .45f), Y = y + i * h; if (k > 0) { velo = e * k; float lv = c > a + 1 ? fminf(118, larg(a + 1, c, 18)) : 0;
        barra(17, Y - 6, 4, 12 * k, 1, .95f, 5); entro(p, 28 + 14 * (1 - k), Y, 18, .92f, 0, 270 - lv, a < f ? a : f); if (lv > 0) entro(a + 1, 306, Y, 18, 1, 2, 118, c); linea(28, Y + 7, 306, Y + 7, 1, .16f); if (q > 0) linea(28, Y + 7, 28 + 278 * q * g, Y + 7, 1.8f, .75f, 3); velo = e; } p = *f ? f + 1 : f; }
  } else if (!strcmp(T, "meteo")) {
    cielo(SK.n, 74, 92, g); scritta(SK.val, 146, 99, 58, 1); entro(SK.sub, 146, 121, 18, .75f, 0, 160); entro(SK.a, 146, 148, 17, .9f * g, 0, 74); entro(SK.b, 306, 148, 15, .65f * g, 2, 80);
  } else if (!strcmp(T, "dado")) { // il dado rotola, rallenta e si ferma sul risultato
    float q = clampf(t / 1.25f, 0, 1), fr = 1 - (1 - q) * (1 - q) * (1 - q), cx = 160, cy = 92, R = 50 * (.7f + .3f * g), an = -PI2 / 4 + (1 - fr) * 11, fin = liscio((t - 1.2f) / .35f); int c = SK.n, L = c == 4 ? 3 : c == 6 ? 4 : c == 8 ? 4 : c == 10 || c == 100 ? 5 : c == 12 ? 5 : 6; if (c == 6) an += PI2 / 8;
    float X[6], Y[6]; for (int i = 0; i < L; i++) { X[i] = cx + R * cosf(an + i * PI2 / L); Y[i] = cy + R * sinf(an + i * PI2 / L); } for (int i = 0; i < L; i++) { int k = (i + 1) % L; linea(X[i], Y[i], X[k], Y[k], 2.6f, .95f, 7); }
    if (L == 6) { float x[3], y[3]; for (int i = 0; i < 3; i++) { x[i] = cx + R * .6f * cosf(an + i * PI2 / 3); y[i] = cy + R * .6f * sinf(an + i * PI2 / 3); } for (int i = 0; i < 3; i++) { int k = (i + 1) % 3; linea(x[i], y[i], x[k], y[k], 1.4f, .38f); linea(x[i], y[i], X[i * 2], Y[i * 2], 1.2f, .3f); linea(x[i], y[i], X[(i * 2 + 1) % 6], Y[(i * 2 + 1) % 6], 1.2f, .3f); linea(x[i], y[i], X[(i * 2 + 5) % 6], Y[(i * 2 + 5) % 6], 1.2f, .3f); } }
    else if (L == 5) for (int i = 0; i < 5; i++) { int k = (i + 1) % 5; float f = .62f; linea(cx + (X[i] - cx) * f, cy + (Y[i] - cy) * f, cx + (X[k] - cx) * f, cy + (Y[k] - cy) * f, 1.4f, .35f); linea(cx + (X[i] - cx) * f, cy + (Y[i] - cy) * f, X[i], Y[i], 1.2f, .3f); }
    else if (c == 8) { linea(X[1], Y[1], X[3], Y[3], 1.2f, .3f); }
    const char *w = SK.val; if (q < 1) { int cambi = (int)(fr * 16); snprintf(b, sizeof b, "%d", 1 + (int)(caso(cambi * 37 + (int)(vDa / 7)) * (c > 1 ? c : 20))); w = b; } float sz = larg(w, nullptr, 40) > 56 ? 40 * 56 / larg(w, nullptr, 40) : 40; velo = e; scritta(w, cx, cy + sz * .35f, sz * (1 + .16f * sinf(fin * PI2 / 2)), q < 1 ? .5f : 1, 1);
    if (q >= 1) { float o = fmodf(t - 1.25f, 1.6f) / 1.6f; int k = SK.tono ? 3 : 1; for (int i = 0; i < k; i++) { float z = fmodf(o + i / 3.f, 1); if (SK.tono || t < 2.8f) arco(cx, cy, R + z * 90, 1.4f, 0, 7, (1 - z) * .5f); } }
    for (int i = 0; i < 9; i++) { float z = onda(TT * 3 + i * 5) * (1 - .75f * fin); linea(20, 60 + i * 8.f, 20 + 54 * z, 60 + i * 8.f, 1.6f, .4f); linea(300, 60 + i * 8.f, 300 - 54 * onda(TT * 3 + i * 5 + 50) * (1 - .75f * fin), 60 + i * 8.f, 1.6f, .4f); }
    velo = e * fin; if (*SK.sub) entro(SK.sub, 160, 159, 16, .85f, 1, 292); if (*SK.a) entro(SK.a, 306, 25, 17, .6f, 2, 110); velo = e;
  } else if (!strcmp(T, "mattino")) { // tutta la giornata in una schermata
    bool m = *SK.val; if (m) { cielo(SK.n, 60, 68, g); scritta(SK.val, 60, 138, 34, 1, 1); entro(SK.sub, 60, 156, 14, .6f * g, 1, 96); linea(116, 46, 116, 46 + 112 * g, 1, .25f); }
    float x0 = m ? 130 : 14; int n = 0; for (const char *p = SK.v; *p; p++) if (*p == ';') n++; if (*SK.v) n++; if (n > 5) n = 5; float h = n > 4 ? 23 : 27, y = n > 3 ? 61 : 72; const char *p = SK.v;
    for (int i = 0; i < n; i++) { const char *f = pezzo(p, ';'), *a = pezzo(p, '|'), *c = a < f ? pezzo(a + 1, '|') : f; float k = liscio((t - .5f - i * .3f) / .45f), Y = y + i * h; if (k > 0) { velo = e * k; float lv = c > a + 1 ? fminf(104, larg(a + 1, c, 18)) : 0; barra(x0 + 2, Y - 6, 3, 11 * k, 1, .9f, 4); entro(p, x0 + 10 + 12 * (1 - k), Y, 15, .7f, 0, 292 - (x0 - 14) - 18 - lv, a < f ? a : f); if (lv > 0) entro(a + 1, 306, Y, 18, 1, 2, 104, c); velo = e; } p = *f ? f + 1 : f; }
  } else { // numero
    float l = larg(SK.val, nullptr, 68), sz = l > 280 ? 68 * 280 / l : 68; float x = 160 - larg(SK.val, nullptr, sz) / 2; decifra(SK.val, nullptr, x, 86 + sz * .35f, sz, 1, 0, t * 16); bool due = *SK.a || *SK.b; entro(SK.sub, 160, due ? 133 : 140, 17, .75f * g, 1, 292); if (*SK.a) entro(SK.a, *SK.b ? 14 : 160, 156, 15, .6f * g, *SK.b ? 0 : 1, 142); if (*SK.b) entro(SK.b, 306, 156, 15, .6f * g, 2, 142);
  }
  float r = schedaFino > schedaDa ? clampf((float)((schedaFino - now) / (schedaFino - schedaDa)), 0, 1) : 0; linea(14, 166, 14 + 292 * r, 166, 1.2f, .4f);
}
static void vAvvio(float u) { // accensione: linea, reticolo, nome
  float t = (float)((now - vDa) / 1000), a = liscio(t / .5f), b = liscio((t - .35f) / .6f), c = clampf((t - .7f) / 1.4f, 0, 1); linea(160 - 152 * a, 85 + 44 * b, 160 + 152 * a, 85 + 44 * b, 1.6f, .8f, 6); linea(160 - 152 * a, 85 - 44 * b, 160 + 152 * a, 85 - 44 * b, 1.6f, .8f, 6);
  if (b > 0) { float x = 160 - larg("K3-T1", nullptr, 58) / 2; decifra("K3-T1", nullptr, x, 104, 58, b, 0, (t - .4f) * 11); } for (int i = 0; i < 40; i++) if (i / 40.f < c) barra(11 + i * 7.65f, 145, 5, 5, .5f, .75f); velo = b; angolari(6, 8, 314, 162, 12, 1.4f, .5f);
}
static void vSonno(float u) { // respiro
  float r = .5f + .5f * sinf(TT * 1.25f), w = 34 + 58 * r; linea(160 - w, 85, 160 + w, 85, 2, .25f + .35f * r, 10); linea(160 - w - 12, 85, 160 - w - 6, 85, 2, .2f); linea(160 + w + 6, 85, 160 + w + 12, 85, 2, .2f); if (hh >= 0) { char b[8]; snprintf(b, sizeof b, "%d:%02d", hh, mm); scritta(b, 160, 152, 18, .32f * u, 1); }
}
static bool mutante(int v) { return v == V_OCCHI || v == V_PENSA || v == V_ASCOLTA || v == V_SONNO; }
static void viste(float dt) { // sceglie la scena e gestisce il passaggio
  int v = now < avvioFino ? V_AVVIO : dorme ? V_SONNO : now < fineFino ? V_FINE : now < cuoreFino ? V_CUORE : now < occhiFino ? V_OCCHI : now >= testoDa && now < testoFino ? V_TESTO : now >= schedaDa && now < schedaFino ? V_SCHEDA : now < oraFino ? V_ORA : now < pensaFino ? V_PENSA : mic.voce ? V_ASCOLTA : now < radarFino ? V_RADAR : now < luceFino ? V_LUCE : timerB ? V_TIMER : V_OCCHI;
  menteAvanti(dt); campoAvanti(dt);
  if (stile > 8 && v != vista && mutante(v) && mutante(vista)) { vista = v; vDa = now; } // le grafiche a pallini si trasformano, senza passare dal nero
  if (v != vista) { vu -= dt / 190; if (vu <= 0) { vu = 0; vista = v; vDa = now; } } else vu = fminf(1, vu + dt / 480);
  if (now - storiaT > 45) { storiaT = now; memmove(storia + 1, storia, sizeof(float) * 39); storia[0] = mic.voce ? clampf(mic.vero ? mic.liv * (.7f + rnd() * .6f) : .25f + .6f * onda((float)fmod(now / 130, 4096)) * onda((float)fmod(now / 410, 4096)), 0, 1) : 0; }
  giroA = fmodf(giroA + dt / 1000 * (.25f + EMO[emo].v * EMO[emo].v * .55f + agita() * 1.4f), PI2);
}
static uint32_t tintaVista() {
  if (tono) { uint32_t p, a; if (vista == V_SCHEDA && SK.tono == 2) { tonV = 0xa8261c; return 0xff8a6e; } toniDi(vista == V_CUORE ? INNAMORATO : vista == V_OCCHI ? (dorme ? ASSONNATO : emo) : NEUTRO, p, a); tonV = p; return a; } // solo le urgenze escono dall'armonia
  return vista == V_CUORE ? 0xff5f7e : vista == V_TIMER ? 0xe9a04b : vista == V_FINE ? 0xe9813b : vista == V_SCHEDA && SK.tono ? (SK.tono == 2 ? 0xe8604c : 0xe9a04b) : vista == V_OCCHI ? (EMO[emo].col ? EMO[emo].col : cfg.col) : cfg.col;
}
uint32_t k3_tinta(int riga, int v) {
  if (tono) { float a = v / 255.f, m = clampf(a * 1.9f, 0, 1), k = clampf((a - .30f) * 1.65f, 0, 1), b = clampf((a - .84f) * 5, 0, 1) * .4f, l = riga & 1 ? .94f : 1; const float A[3] = {F.r, F.g, F.bl}; int c[3]; for (int i = 0; i < 3; i++) c[i] = (int)(mix(mix(mix(5 + tR[i] * .035f, tR[i], m), A[i], k), 255, b) * l); return (uint32_t)(c[0] << 16 | c[1] << 8 | c[2]); }
  float a = clampf(v / 215.f, 0, 1), w = clampf((v - 205) / 50.f, 0, 1) * .42f, l = riga & 1 ? .93f : 1; int r = (int)(mix(mix(10, F.r, a), 255, w) * l), g = (int)(mix(mix(14, F.g, a), 255, w) * l), b = (int)(mix(mix(10, F.bl, a), 255, w) * l); return (uint32_t)(r << 16 | g << 8 | b);
}
int k3_due(void) { return stile > 5 && (vista == V_OCCHI || vista == V_PENSA || vista == V_ASCOLTA || vista == V_SONNO); }
int k3_piano(void) { return !k3_due() || stile > 8; }
uint32_t k3_colore(int riga, int v, int w) { // unisce guscio (v) e fibre (w)
  if (stile > 8) { float a = v / 255.f, m = clampf(a * 1.7f, 0, 1), k = clampf((a - .38f) * 1.7f, 0, 1), b = clampf((a - .86f) * 4, 0, 1) * .5f, l = riga & 1 ? .95f : 1; static const float F0[3] = {5, 7, 12}; int c[3]; for (int i = 0; i < 3; i++) c[i] = (int)(mix(mix(mix(tono ? 4 + cR[i] * .035f : F0[i], cR[i], m), cR[3 + i], k), 255, b) * l); return (uint32_t)(c[0] << 16 | c[1] << 8 | c[2]); }
  float a = v / 255.f, b = w / 255.f, l = riga & 1 ? .94f : 1, k = a * a * a * a, h = clampf((b - .55f) * 2.2f, 0, 1), m = b * (1.15f - .15f * b); int r = (int)(fminf(255, 6 + a * 66 + k * 165 + m * calR) * l), g = (int)(fminf(255, 8 + a * 172 + k * 74 + m * calG * (.72f + .3f * b) + h * 46) * l), z = (int)(fminf(255, 13 + a * 222 + k * 20 + m * calB * .85f + h * 48) * l); return (uint32_t)(r << 16 | g << 8 | z);
}
// ---------------------------------------------------------------- luci sul petto
// Sette LED sulla scheda audio, rivolti in avanti. Quattro escono dalle fessure della colonna nera, tre schiariscono il bianco lì accanto.
static float ALT[K3_LED] = {0, .33f, .67f, 1, .12f, .5f, .88f}; // altezza sul petto, 0 in alto
uint8_t *k3_luci(void) {
  static uint8_t fuori[K3_LED * 3]; static float L[K3_LED], C[3]; static double prima = 0; const float dt = clampf((float)(now - prima), 0, 100), s = (float)fmod(now / 1000, 4096); prima = now;
  float v[K3_LED], sale = 45, scende = 130; uint32_t c = k3_due() ? (stile > 8 ? (uint32_t)((int)mix(cR[0], cR[3], .5f) << 16 | (int)mix(cR[1], cR[4], .5f) << 8 | (int)mix(cR[2], cR[5], .5f)) : (uint32_t)((int)calR << 16 | (int)calG << 8 | (int)calB)) : tintaVista(); bool arco7 = false; // lo stesso colore che ha lo schermo
  auto colonna = [&](float liv) { for (int i = 0; i < K3_LED; i++) v[i] = i < 4 ? clampf(liv * 4.4f - (3 - i), .03f, 1) : clampf(liv * 1.2f, .03f, 1) * .6f; }; // si riempie dal basso
  if (vista == V_AVVIO) { float t = (float)(now - vDa) / 1000; for (int i = 0; i < K3_LED; i++) v[i] = clampf((t - .25f - (1 - ALT[i]) * .9f) * 4, 0, 1) * (t > 1.9f ? .45f : 1); }
  else if (dorme) { float b = .5f - .5f * cosf(s * PI2 / 5.6f); for (int i = 0; i < K3_LED; i++) v[i] = i < 4 ? .02f + .13f * b * b * (1 - .5f * fabsf(ALT[i] - .5f)) : 0; scende = 400; } // un respiro ogni 5-6 secondi
  else if (vista == V_FINE) { bool su = fmodf(s * 2.6f, 1) < .5f; for (int i = 0; i < K3_LED; i++) v[i] = (i < 4 ? (i & 1) == su : su) ? 1 : .06f; scende = 60; } // tempo scaduto: si alternano
  else if (vista == V_CUORE) { float q = fmodf((float)((now - vDa) / 1000) * 1.15f, 1), b = expf(-q * 7) + .65f * (q > .22f ? expf(-(q - .22f) * 7) : 0); for (int i = 0; i < K3_LED; i++) v[i] = .12f + .88f * clampf(b, 0, 1); scende = 70; } // batte insieme al cuore sullo schermo
  else if (now - colpoDa < 420) { float q = (float)(now - colpoDa); for (float &x : v) x = q < 90 ? 1 : .05f; c = 0xffffff; sale = 15; scende = 110; } // un lampo solo. Nessun programma lampeggia più di tre volte al secondo: chi soffre di epilessia fotosensibile può star male
  else if (now < festaFino && EMO[emo].v > .2f) { arco7 = true; for (int i = 0; i < K3_LED; i++) v[i] = .45f + .55f * clampf(sinf(s * 9 - ALT[i] * 5), 0, 1); }
  else if (vista == V_SCHEDA && SK.tono == 2) { float q = fmodf(s * 1.1f, 1); bool su = q < .12f || (q > .24f && q < .36f); for (float &x : v) x = su ? 1 : .08f; scende = 60; } // avviso urgente: due lampi
  else if (vista == V_ASCOLTA) { colonna(mic.vero ? clampf(mic.liv * 1.5f, 0, 1) : .25f + .5f * onda(s * 5) * onda(s * 1.7f)); sale = 30; }
  else if (vista == V_PENSA) { float p = .5f - .5f * cosf(s * 4.4f); for (int i = 0; i < K3_LED; i++) { float d = (ALT[i] - p) * 3.2f; v[i] = .05f + .95f * expf(-d * d) * (i < 4 ? 1 : .35f); } } // una luce che va su e giù
  else if (parla) { colonna(livOut > .06f ? .22f + clampf((altVoce - .3f) / .6f, 0, 1) * .8f : .05f); sale = 22; scende = 90; } // la colonna segue la melodia: più acuto, più in alto
  else if (vista == V_TIMER) { float r = timerB > timerA ? clampf((float)((timerB - now) / (timerB - timerA)), 0, 1) : 0; bool ult = timerB - now < 10000; for (int i = 0; i < K3_LED; i++) v[i] = i < 4 ? clampf(r * 4 - (3 - i), .03f, 1) * (.55f + .1f * sinf(s * 3)) : 0; if (ult) for (float &x : v) x = fmodf(s, 1) < .35f ? .9f : .05f; } // si spengono dall'alto man mano che il tempo passa
  else if (vista == V_RADAR) { float p = fmodf(s * .8f, 1.3f); for (int i = 0; i < K3_LED; i++) { float d = (1 - ALT[i] - p) * 4; v[i] = .06f + .8f * expf(-d * d); } }
  else if (vista == V_LUCE || luce) { for (float &x : v) x = 1; }
  else { // a riposo: un respiro, e ogni tanto una luce cambia da sola, più spesso se è agitato
    float b = .5f - .5f * cosf(s * PI2 / 4.2f), a = agita(); for (int i = 0; i < K3_LED; i++) { int k = (int)(s * (.55f + a * 2.2f) + i * .37f); float d = caso(k * 13 + i * 7 + 5); v[i] = (i < 4 ? .13f : .05f) + .12f * b + (i < 4 && d > .74f ? .45f + a * .4f : 0); }
    if (EMO[emo].v < -.3f) for (float &x : v) x *= .6f; scende = 260; }
  float cc[3] = {(float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255)}, mn = fminf(cc[0], fminf(cc[1], cc[2])), mx = fmaxf(1, fmaxf(cc[0], fmaxf(cc[1], cc[2]))); // i LED sbiancano i colori tenui: qui si rafforzano
  for (int i = 0; i < 3; i++) { float x = mx - mn < 24 ? 1 : (cc[i] - mn * .82f) / (mx - mn * .82f); C[i] = mix(C[i], x * x * 255, clampf(dt / 160, 0, 1)); }
  float g = powf(cfg.led / 10, 1.6f) * (hh >= 23 || (hh >= 0 && hh < 7) ? .45f : 1), somma = 0, px[K3_LED][3]; // di notte più basse
  for (int i = 0; i < K3_LED; i++) { L[i] = mix(L[i], clampf(v[i], 0, 1), clampf(dt / (v[i] > L[i] ? sale : scende), 0, 1)); float l = L[i] * L[i] * g; for (int k = 0; k < 3; k++) { px[i][k] = l * (arco7 ? 127 + 127 * sinf(s * 2.4f + i * .9f + k * 2.094f) : C[k]); somma += px[i][k]; } }
  float freno = somma > 1900 ? 1900 / somma : 1; for (int i = 0; i < K3_LED * 3; i++) fuori[i] = (uint8_t)clampf(px[i / 3][i % 3] * freno, 0, 255); return fuori; // il freno tiene la corrente sotto circa 150 mA
}
static void vSotto() { // la traduzione di quello che sta dicendo, in basso. Dove c'è già una frase scritta non serve
  static float a = 0; static double prima = 0; if (parla) SO.fine = now + 1300; float dt = clampf((float)(now - prima), 0, 100); prima = now;
  bool su = SO.n && now < SO.fine && vista != V_AVVIO && vista != V_TESTO && vista != V_SCHEDA && vista != V_CUORE && vista != V_ORA && !(now >= testoDa - 400 && now < testoFino); a = clampf(a + (su ? dt / 160 : -dt / 260), 0, 1); if (vista == V_CUORE || vista == V_TESTO || vista == V_SCHEDA) a = 0; if (a <= 0 || !SO.n) return;
  int k = 0; if (parla) { while (k < SO.n - 1 && vt >= SO.w[k + 1].da - 60) k++; } else k = SO.n - 1; const float sz = 23; int da = 0, z = 0; // pagine: solo le parole che ci stanno
  for (int i = 0; i < SO.n; i++) { if (i > da && larg(SO.t + SO.w[da].a, SO.t + SO.w[i].b, sz) > 292) { if (k < i) break; da = i; } z = i; }
  int W = K3_W * Z; for (int y = 128 * Z; y < K3_H * Z; y++) { float b = 1 - a * clampf((y / (float)Z - 128) / 13, 0, 1); for (int x = 0; x < W; x++) { fb[y * W + x] = (uint8_t)(fb[y * W + x] * b); if (stile > 5) fb2[y * W + x] = (uint8_t)(fb2[y * W + x] * b); } }
  velo = a; nTG = 0; const char *ini = SO.t + SO.w[da].a, *fin = SO.t + SO.w[z].b; float l = larg(ini, fin, sz), s2 = l > 304 ? sz * 304 / l : sz, x = 160 - fminf(l, 304) / 2;
  for (int i = da; i <= z; i++) { const char *p = SO.t + SO.w[i].a, *q = SO.t + (i < z ? SO.w[i + 1].a : SO.w[i].b); bool ora = i == k; scritta(p, x, 161, s2, ora ? 1 : i < k ? .62f : .34f, 0, q); x += larg(p, q, s2); } velo = 1;
}
void k3_disegna(void) {
  memset(fb, 0, (size_t)(K3_W * K3_H * Z * Z)); if (stile > 5) memset(fb2, 0, (size_t)(K3_W * K3_H * Z * Z)); TT = (float)fmod(now / 1000, 4096); velo = 1; nTG = 0; float u = vu; char b[16];
  switch (vista) { case V_OCCHI: vOcchi(u); break; case V_AVVIO: velo = u > .02f || now - vDa < 400 ? 1 : 0; vAvvio(u); break; default: velo = liscio(u); if (stile > 5 && (vista == V_PENSA || vista == V_ASCOLTA || vista == V_SONNO)) { vMente(u, vista); break; } switch (vista) { case V_TIMER: vTimer(u); break; case V_FINE: vFine(u); break; case V_ORA: vOra(u); break; case V_TESTO: vTesto(u); break; case V_PENSA: vPensa(u); break; case V_ASCOLTA: vAscolta(u); break; case V_RADAR: vRadar(u); break; case V_LUCE: vLuce(u); break; case V_SCHEDA: vScheda(u); break; case V_SONNO: vSonno(u); break; case V_CUORE: vCuore(u); break; } }
  if (cfg.sott) vSotto();
  velo = 1; nTG = 0; if (vista != V_AVVIO && u < 1) { float w = sinf(u * 3.1416f); linea(160 - 150 * w, 85, 160 + 150 * w, 85, 1.4f, .7f * w, 6); } // lampo di passaggio
  if (vista == V_OCCHI) { velo = u;
    if (timerB) { float p = clampf((float)((now - timerA) / (timerB - timerA)), 0, 1); arco(300, 20, 11, 1, 0, 7, .3f); arco(300, 20, 11, 3, -PI2 / 4, -PI2 / 4 + PI2 * p, .9f); } else if (hh >= 0) { snprintf(b, sizeof b, "%d:%02d", hh, mm); scritta(b, 8, 21, 16, .42f); }
    if (luce) { disco(311 - (timerB ? 32 : 0), 15, 3, .7f, 5); }
    float t = (float)((now - agganciaDa) / 450); if (t < 1.6f) { float k = 1 - liscio(t); velo = u * clampf((1.6f - t) * 2, 0, 1); angolari(6 + 34 * k, 8 + 22 * k, 314 - 34 * k, 162 - 22 * k, 12, 1.5f, .75f); } }
  velo = 1; if (now < scalaFino && vista != V_TESTO) { velo = clampf((float)((scalaFino - now) / 300), 0, 1); for (int g = -120; g <= 120; g += 10) { float x = 160 - (g - gira) * 2.6f; if (x > 8 && x < 312) linea(x, 166 - (g % 30 ? 4 : 9), x, 166, 1.3f, g >= -90 && g <= 90 ? .7f : .15f); } linea(160, 149, 160, 154, 3, 1, 5); }
  if (guardato && vista != V_AVVIO) { velo = 1; nTG = 0; for (int y = 2 * Z; y < 21 * Z; y++) { memset(fb + y * K3_W * Z + 114 * Z, 0, (size_t)(92 * Z)); if (stile > 5) memset(fb2 + y * K3_W * Z + 114 * Z, 0, (size_t)(92 * Z)); } disco(127, 12, 3.6f, .55f + .45f * sinf(TT * 5), 6); scritta("DIRETTA", 137, 16.5f, 14, 1); }
  // disturbo del segnale: quando è stordito o prende un colpo
  float ds = emo == STORDITO && !dorme ? .8f : now - colpoDa < 260 ? 1 : 0; if (ds > 0) for (int k = 0, seme = (int)(TT * 14); k < 5; k++) { if (caso(seme * 7 + k) > .62f * ds) continue; int y0 = (int)(caso(seme * 13 + k) * K3_H) * Z, n = (3 + (int)(caso(seme * 17 + k) * 16)) * Z, sp = (int)((caso(seme * 19 + k) - .5f) * 52) * Z, W = K3_W * Z; for (int y = y0; y < y0 + n && y < K3_H * Z; y++) { for (int l = 0; l < (stile > 5 ? 2 : 1); l++) { uint8_t *p = (l ? fb2 : fb) + y * W; if (sp > 0) { memmove(p + sp, p, (size_t)(W - sp)); memset(p, 0, (size_t)sp); } else if (sp < 0) { memmove(p, p - sp, (size_t)(W + sp)); memset(p + W + sp, 0, (size_t)-sp); } } } }
}


// ---------------------------------------------------------------- ciclo
void k3_init(uint32_t s) {
#ifdef ESP_PLATFORM
  memcpy(PAR, PAR0, sizeof PAR);
#endif
  rs = s ? s : 7; F.o = 0; vDa = now; avvioFino = now + 2700; faccia(NEUTRO, 0); fraseInizio(); suona("acceso ciao"); msg("{\"t\":\"evento\",\"n\":\"acceso\"}"); }
// ---- specchio. Lo stato viaggia come lista di numeri: prima quelli semplici, poi le scadenze in millisecondi da adesso (-1: passata)
static double *SCAD[] = {&avvioFino, &fineFino, &cuoreFino, &occhiFino, &testoDa, &testoFino, &schedaDa, &schedaFino, &oraFino, &pensaFino, &radarFino, &luceFino, &scalaFino, &festaFino, &colpoDa, &agganciaDa, &timerA, &timerB, &tAltri[0].a, &tAltri[0].b, &tAltri[1].a, &tAltri[1].b, &occhioDaFino[0], &occhioDaFino[1], &batteA};
enum { NSEMPLICI = 16, NSCAD = sizeof SCAD / sizeof *SCAD, TIMERA = 16 };
const char *k3_vivo(void) {
  static char b[420]; int f = dorme | orecchie << 1 | luce << 2 | offeso << 3 | mic.voce << 4 | viso.c << 5; const float S[NSEMPLICI] = {(float)emo, forza * 100, (float)f, umore * 100, energia * 100, affetto * 100, gira * 10, incl * 10, F.x * 10, F.y * 10, F.piega * 10, mic.liv * 100, viso.g, latoDubbio, (float)(now - sonnoDa > 1e8 ? 1e8 : now - sonnoDa), 0};
  int l = snprintf(b, sizeof b, "{\"t\":\"vivo\",\"a\":["); for (float x : S) l += snprintf(b + l, sizeof b - l, "%d,", (int)lroundf(x));
  for (int i = 0; i < NSCAD && l < (int)sizeof b - 14; i++) { double d = *SCAD[i] - now; bool passata = i < 14 || i >= 22 ? d <= 0 && i != 4 && i != 6 && i != 24 : false; if (i >= TIMERA && i < 22 && !*SCAD[i | 1]) passata = true; l += snprintf(b + l, sizeof b - l, i ? ",%d" : "%d", passata ? -1 : (int)fmax(-9e7, fmin(9e7, d))); }
  snprintf(b + l, sizeof b - l, "]}"); return b;
}
void k3_segui(const char *j) {
  const char *p = campo(j, "a"); if (!p || *p != '[') return; double a[NSEMPLICI + NSCAD]; int n = 0; for (p++; n < NSEMPLICI + NSCAD; n++) { char *e; a[n] = strtod(p, &e); if (e == p || !isfinite(a[n])) break; p = *e == ',' ? e + 1 : e; } if (n < NSEMPLICI + NSCAD) return;
  bool primo = !segue; segue = true; segueDa = now; int f = (int)a[2]; emo = (int)clampf((float)a[0], 0, NEMO - 1); emoFino = 0; forza = clampf((float)a[1] / 100, .3f, 1.5f); bool d = f & 1; if (d != dorme || primo) sonnoDa = now - a[14]; dorme = d; orecchie = f >> 1 & 1; orecchieFino = now + 9e6; luce = f >> 2 & 1; offeso = f >> 3 & 1; mic.voce = f >> 4 & 1; mic.vero = true; viso.c = f >> 5 & 1;
  umore = clampf((float)a[3] / 100, -1, 1); energia = clampf((float)a[4] / 100, 0, 1); affetto = clampf((float)a[5] / 100, 0, 1); SG.g = clampf((float)a[6] / 10, -90, 90); SG.i = clampf((float)a[7] / 10, BASSO, ALTO); SG.x = clampf((float)a[8] / 10, -60, 60); SG.y = clampf((float)a[9] / 10, -40, 40); SG.piega = clampf((float)a[10] / 10, -30, 30); mic.liv = clampf((float)a[11] / 100, 0, 1); viso.g = clampf((float)a[12], -90, 90); latoDubbio = (float)a[13];
  double fineP = fineFino; for (int i = 0; i < NSCAD; i++) { double v = a[NSEMPLICI + i], &x = *SCAD[i]; if (i >= TIMERA && i < 22) { if (v == -1 && a[NSEMPLICI + (i | 1)] == -1) { x = 0; continue; } } else if (v == -1) { if (x > now) x = now; continue; } v += now; if (fabs(v - x) > (i >= TIMERA && i < 22 ? 400 : 60)) x = v; } // piccoli ritardi della rete: non si sposta niente
  if (fineFino > now && fineP <= now) { strcpy(tFine, tNome); }
}
static void lasciaSegui() { segue = false; orecchie = false; mic.voce = false; viso.c = false; viso.da = -1; ultimo = now; emoFino = now + 1; chiacchiera = now + 9000; aG.x = gira; aI.x = incl; aG.v = aI.v = aG.a = aI.a = 0; tg = gira; ti = incl; nM = 0; tieniFino = 0; }
static void seguiPasso() { mic.attesa = 0; mic.sotto = now; direA = poi.quando = 0; chiacchiera = now + 9e6; ultimo = now; emoFino = 0; viso.da = -1; dito.giu = false; nM = 0; }
void k3_tick(float dt) {
  now += dt; if (segue && now - segueDa > 4000) lasciaSegui(); if (segue) seguiPasso(); float q = fminf(1, dt * .011f), s = dt / 1000; bool visto = now < manoFino || viso.c;
  // risposta alla voce, se il Mac non ha già risposto lui
  if (mic.attesa && now > mic.attesa) { char b[40]; int n = (int)clampf(mic.sill, 1, 7); mic.attesa = 0; static const char *C[] = {"", "", " domanda", " si", " boh", " ehi"}; scena("_risposta", 1); float x = rnd(); if (x < .12f) snprintf(b, sizeof b, "^%d", n < 3 ? 3 : n); else snprintf(b, sizeof b, "~%d%s", n, C[(int)(rnd() * 6)]); strcpy(daDire, b); }
  if (emoFino && now > emoFino && !dorme && !mic.voce) { emoFino = 0; emo = NEUTRO; extraI = 0; forza = 1; msg("{\"t\":\"faccia\",\"e\":\"neutro\"}"); }
  scenaAvanti(); umore *= expf(-s / 150); affetto = fmaxf(.1f, affetto - s / 2400); torto = fmaxf(0, torto - s / 90);
  { bool notte = hh >= 0 && (hh >= 23 || hh < 7); float meta = notte ? .35f : .65f; energia = dorme ? fminf(1, energia + s / 60) : mix(energia, meta, 1 - expf(-s / 180)); }
  if (offeso && now - offesoDa > 60000) { offeso = false; torto = 0; }
  if (now < manoFino && !viso.c) { viso.perso = now; viso.cercato = viso.triste = false; }
  if (!viso.c && viso.da >= 0 && !dorme && !orecchie && !segue) { double via = now - viso.perso; if (via > 5000 && !viso.cercato) { viso.cercato = true; faccia(CURIOSO, 5000); radarFino = now + 5000; muovi("cerca"); suona(rnd() < .5f ? "domanda" : "ehi domanda"); } if (via > 14000 && !viso.triste) { viso.triste = true; faccia(affetto > .35f ? TRISTE : ANNOIATO, 4000); suona(rnd() < .5f ? "triste" : "uffa"); } }
  if (orecchie) { ultimo = now; if (now > orecchieFino) { orecchie = false; mic.voce = false; emoFino = now + 1; } } // se nessuno dice che hai finito, dopo un po' smette da solo
  if (timerB && now >= timerB && !orecchie && !segue) { timerB = 0; sveglia(); msg("{\"t\":\"evento\",\"n\":\"timer\"}"); fineFino = now + 4200; occhiFino = 0; strcpy(tFine, tNome); faccia(SORPRESO, 6500); suona(*tSuono ? tSuono : "allarme allarme"); }
  if (!dorme && !timerB && !mic.voce && now - ultimo > cfg.sonno * 60000) addormenta(true);
  if (now > chiacchiera) { chiacchiera = now + (26 - cfg.chiac * 2.2f) * 1000 * (.6f + rnd() * .8f); if (cfg.chiac > 0 && !dorme && !parla && emo == NEUTRO && !mic.voce && !timerB && vista == V_OCCHI) { scena(offeso ? "_offeso" : "_noia", 0); } }
  // testa: decide dove andare, poi ci va piano (vedi Asse)
  { static float posaG = 0, posaI = 0, metaG = 0, metaI = 0; static double posaA = 5000, miraDa = 0; static bool dormiva = false; float ms = 0; bool lenta = false;
    calma = dorme ? 2 : clampf(1.25f - energia * .4f, .8f, 1.25f) * (emo == TRISTE || emo == ANNOIATO ? 1.35f : emo == ASSONNATO ? 1.6f : emo == INNAMORATO || emo == COMMOSSO ? 1.25f : emo == ENTUSIASTA || emo == DIVERTITO ? .8f : emo == SPAVENTATO ? .6f : 1);
    float alto = viso.c ? (rad.attivo ? viso.a : K3_RIPOSO + viso.a * .5f) : now - viso.perso < 8000 ? base : (float)K3_RIPOSO; if (now < manoFino) alto = K3_RIPOSO + manoA * .5f;
    if (fabsf(alto - base) > (rad.attivo ? 2.5f : 1.f)) base = alto;
    if (now >= tieniFino && nM) { tg = clampf(coM[0].g, -90, 90); ti = clampf(coM[0].i, BASSO + 2, ALTO); ms = coM[0].ms; lenta = coM[0].lenta; tieniFino = now + ms; memmove(coM, coM + 1, sizeof(Mossa) * (size_t)--nM); if (!nM) posaA = now + ms + 1800 + rnd() * 2500; }
    else if (now >= tieniFino) {
      if (dorme != dormiva) { dormiva = dorme; posaG = posaI = 0; posaA = now + 4000; }
      if (now > posaA) { // piccoli movimenti spontanei: più è vivace, più sono frequenti
        float viv = cfg.vita / 6 * (.6f + energia * .7f); posaA = now + (dorme ? 5200 : 3200) + rnd() * 5200 / fmaxf(viv, .15f);
        if (dorme) posaI = posaI > .5f ? 0 : 3 + rnd() * 2; // respira
        else if (cfg.vita < .5f) posaG = posaI = 0;
        else if (visto) { posaG = (rnd() - .5f) * 9; posaI = (rnd() - .5f) * 6; if (rnd() < .35f) posaG = posaI = 0; } // ti guarda, ma non è una statua
        else { posaG = rnd() < .4f ? 0 : (rnd() - .5f) * 56; posaI = (rnd() - .55f) * 14; }
      }
      float g = visto ? (now < manoFino ? manoG : viso.g) + posaG : dorme ? tg : posaG, i = dorme ? BASSO + 2 + posaI : base + EMO[emo].g * .75f + extraI + posaI; g = clampf(g, -88, 88); i = clampf(i, BASSO + 2, ALTO);
      bool corre = fabsf(aG.v) > 2.5f; // da fermo aspetta che valga la pena; quando è già in moto segue senza strappi
      if (fabsf(g - tg) > (corre || !visto ? .4f : 4) || (fabsf(g - tg) > 1.5f && now - miraDa > 1500)) { tg = g; miraDa = now; }
      if (fabsf(i - ti) > (fabsf(aI.v) > 4 ? .4f : 1.8f)) ti = i;
    }
    float mg = clampf(tg + extraG, -90, 90), mi = clampf(ti + (mic.voce && !dorme ? 3 : 0), BASSO, ALTO);
    // una mossa rapida dura quanto dice lei, una lenta riempie il suo tempo, lo sguardo prende il tempo naturale
    for (int k = 0; k < 2; k++) { Asse &q = k ? aI : aG; float &m = k ? metaI : metaG, n = k ? mi : mg, d = durata(n - q.x) * (k ? 1.1f : 1); if (fabsf(n - m) <= .3f) continue; m = n; tragitto(q, n, lenta ? clampf(ms * .78f, d, d * 3) : ms > 0 ? fminf(ms, d) : fmaxf(d, 650)); }
    avanti(aG, s); avanti(aI, s); if (segue) { float k = 1 - expf(-dt / 70); gira = mix(gira, SG.g, k); incl = mix(incl, SG.i, k); } else { gira = clampf(aG.x, -90, 90); incl = clampf(aI.x, BASSO, ALTO); } }
  // sguardo: gli occhi arrivano prima della testa (+ = destra dello schermo, cioè sinistra del droide)
  if (now > sguardoA) { sguardoA = now + 900 + rnd() * 2600; if (rnd() < .45f || now < testoFino) gx = gy = 0; else { gx = rnd() * 90 - 45; gy = emo == PENSIEROSO ? -24 : rnd() * 28 - 14; } }
  float bx = gx, by = gy; if (visto) { float g = now < manoFino ? manoG : viso.g, a = now < manoFino ? manoA : viso.a; bx = clampf(-(g - gira) * 2.4f - g * .7f, -56, 56); by = clampf(-a * 1.5f, -30, 30); }
  else if (fabsf(tg - gira) > 8) bx = tg > gira ? -45 : 45;
  if (visto && !dorme && !segue) { static double via = 6000, fin = 0; static float vx = 0, vy = 0; if (now > via) { via = now + 3500 + rnd() * 6000; fin = now + 450 + rnd() * 800; vx = (rnd() - .5f) * 90; vy = (rnd() - .5f) * 34; if (emo == NEUTRO && rnd() < .45f) { static const int M[] = {CURIOSO, FURBO, FELICE, PENSIEROSO}; emo = umore < -.3f ? ANNOIATO : M[(int)(rnd() * 4)]; emoFino = now + 700 + rnd() * 900; forza = .6f; } } if (now < fin) bx = vx, by = vy; }
  if ((emo == OFFESO || emo == ANNOIATO) && !dito.giu) { bx = gx < 0 ? -48 : 48; by = 12; }
  if (dito.giu) { bx = clampf((dito.x - 240) * .25f, -56, 56); by = clampf((dito.y - 128) * .3f, -30, 30); }
  if (dorme) bx = by = 0; if (segue) { bx = SG.x; by = SG.y; } F.x = mix(F.x, bx, q * .8f); F.y = mix(F.y, by, q * .8f); F.piega = mix(F.piega, segue ? SG.piega : viso.c && !dorme ? clampf(viso.piega, -25, 25) * .7f : emo == CONFUSO ? 11 * (latoDubbio < 0 ? -1 : 1) : 0, q * .5f);
  // forma degli occhi: emozione più umore di fondo
  Emo e = EMO[emo]; if (emo == NEUTRO) { if (umore > 0) e.b = umore * .3f; else { e.t = -umore * .22f; e.k = umore * .16f; } } { float z = forza; e.o = 1 + (e.o - 1) * z; e.t *= .6f + .4f * z; e.k *= z; e.b *= .5f + .5f * z; e.a *= z; } if (emo == DIVERTITO) F.y += sinf((float)fmod(now / 55, 6.28318)) * 2.2f; if (mic.voce) e.o *= 1 + mic.liv * .12f;
  F.o = mix(F.o, e.o, q); F.t = mix(F.t, e.t, q); F.k = mix(F.k, e.k, q); F.b = mix(F.b, e.b, q); F.a = mix(F.a, e.a, q); 
  viste(dt); uint32_t c = tintaVista(); F.r = mix(F.r, c >> 16 & 255, q); F.g = mix(F.g, c >> 8 & 255, q); F.bl = mix(F.bl, c & 255, q); for (int i = 0; i < 3; i++) tR[i] = mix(tR[i], (float)(tonV >> (16 - 8 * i) & 255), q);
  if (now > batteA + 170) { batteA = now + (emo == SPAVENTATO ? 500 : 1800) + rnd() * 3800; } if (F.forma != e.forma && now < batteA) batteA = now;
  batte = now > batteA ? sinf(clampf((float)(now - batteA) / 170, 0, 1) * 3.14159f) : 0; if (now > batteA + 80) F.forma = e.forma;
  if (!parla) livOut = mix(livOut, 0, q); if (now - mic.sotto > 1500 && !mic.voce) mic.liv *= .95f;
}
float k3_gira(void) { return gira; } float k3_inclina(void) { return incl; } int k3_luce(void) { return luce; }


#ifdef __wasm__ // solo per il simulatore: memoria di scambio, ingrandimento e immagine già colorata
static uint32_t rgba[K3_W * K3_H * ZMAX * ZMAX]; static char ing[2048]; static int16_t aud[4096];
K3_API void k3_scala(int z) { Z = z < 1 ? 1 : z > ZMAX ? ZMAX : z; }
K3_API char *k3_ing(void) { return ing; } K3_API int16_t *k3_aud(void) { return aud; }
K3_API uint32_t *k3_rgba(void) { if (k3_due()) { static uint32_t TAV[32768]; for (int i = 0; i < 32768; i++) { int a = i >> 7 & 127, b = i & 127; uint32_t c = k3_colore(i >> 14, a * 2 + a / 64, b * 2 + b / 64); TAV[i] = 0xff000000u | (c & 255) << 16 | (c & 0xff00) | c >> 16; } int W = K3_W * Z; for (int y = 0; y < K3_H * Z; y++) for (int x = 0; x < W; x++) { rgba[y * W + x] = TAV[(y / Z & 1) << 14 | (fb[y * W + x] >> 1) << 7 | fb2[y * W + x] >> 1]; } return rgba; } uint32_t P[2][256]; for (int r = 0; r < 2; r++) for (int i = 0; i < 256; i++) { uint32_t c = k3_tinta(r, i); P[r][i] = 0xff000000u | (c & 255) << 16 | (c & 0xff00) | c >> 16; } int W = K3_W * Z; for (int y = 0; y < K3_H * Z; y++) { const uint32_t *p = P[y / Z & 1]; for (int x = 0; x < W; x++) rgba[y * W + x] = p[fb[y * W + x]]; } return rgba; }
#endif
