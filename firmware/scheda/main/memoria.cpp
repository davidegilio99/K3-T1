#include "scheda.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>
#include <stdio.h>
Conf conf = {"", "", 0, 0, 1, 1, 1, 0, 0, 10.5f, {0, 1, 2, 3, 4, 5, 6}};
static nvs_handle_t h; static struct { char n[33], p[65]; } RETI[6]; static int nR = 0;
void memoriaInizia(void) {
  if (nvs_flash_init() != ESP_OK) { nvs_flash_erase(); nvs_flash_init(); } if (nvs_open("k3", NVS_READWRITE, &h) != ESP_OK) return;
  Conf c; size_t n = sizeof c; if (nvs_get_blob(h, "conf", &c, &n) == ESP_OK && n == sizeof c) conf = c; conf.server[sizeof conf.server - 1] = conf.chiave[sizeof conf.chiave - 1] = 0;
  n = sizeof RETI; if (nvs_get_blob(h, "reti", RETI, &n) == ESP_OK) nR = (int)(n / sizeof RETI[0]);
}
void memoriaSalva(void) { nvs_set_blob(h, "conf", &conf, sizeof conf); nvs_commit(h); }
int retiNumero(void) { return nR; }
bool rete(int i, char *nome, size_t n, char *pass, size_t m) { if (i < 0 || i >= nR) return false; snprintf(nome, n, "%s", RETI[i].n); snprintf(pass, m, "%s", RETI[i].p); return true; }
void reteAggiungi(const char *nome, const char *pass) { // le ultime sei; una già nota si aggiorna
  if (!*nome) return; int k = -1; for (int i = 0; i < nR; i++) if (!strcmp(RETI[i].n, nome)) k = i; if (k < 0) { if (nR == 6) { memmove(RETI, RETI + 1, sizeof RETI[0] * 5); nR = 5; } k = nR++; }
  snprintf(RETI[k].n, sizeof RETI[k].n, "%s", nome); snprintf(RETI[k].p, sizeof RETI[k].p, "%s", pass); nvs_set_blob(h, "reti", RETI, sizeof RETI[0] * nR); nvs_commit(h);
}
void cuoreSalva(void) { float c[3]; { Presa p; for (int i = 0; i < 3; i++) c[i] = k3_stato(i); } nvs_set_blob(h, "cuore", c, sizeof c); nvs_commit(h); }
void cuoreRicorda(void) { float c[3]; size_t n = sizeof c; if (nvs_get_blob(h, "cuore", c, &n) != ESP_OK || n != sizeof c) return; char b[96]; snprintf(b, sizeof b, "{\"t\":\"ricorda\",\"umore\":%.3f,\"energia\":%.3f,\"affetto\":%.3f}", c[0], c[1], c[2]); comanda(b); }
