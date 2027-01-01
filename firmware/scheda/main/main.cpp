// K3-T1, programma della scheda. Si compila su GitHub (.github/workflows/scheda.yml) e si carica dalla pagina /installa dell'app.
#include "scheda.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static SemaphoreHandle_t motore; void prendi(void) { xSemaphoreTakeRecursive(motore, portMAX_DELAY); } void lascia(void) { xSemaphoreGiveRecursive(motore); }
// ---- specchio: finché l'app lo chiede, riceve lo stato del motore dieci volte al secondo e una copia di quello che finisce sullo schermo. Lo manda un compito a parte: la rete lenta non ferma i servo
static const char *COPIE[] = {"schermo", "cuore", "scheda", "timer", "ferma"}; static char *copia[5]; static volatile int nuova = 0; static volatile int64_t specchioFino = 0;
static void copiaDi(const char *j) { cJSON *o = cJSON_Parse(j), *t = cJSON_GetObjectItem(o, "t"); for (int i = 0; i < 5; i++) if (cJSON_IsString(t) && !strcmp(t->valuestring, COPIE[i])) { size_t n = strlen(j) + 20; char *c = (char *)heap_caps_malloc(n, MALLOC_CAP_SPIRAM); if (!c) break; snprintf(c, n, "{\"t\":\"eco\",\"c\":%s}", j); { Presa p; free(copia[i]); copia[i] = c; nuova = nuova | 1 << i; } } cJSON_Delete(o); }
void specchia(int s) { int64_t ora = esp_timer_get_time(); if (s > 0 && ora > specchioFino) nuova = 15; specchioFino = s > 0 ? ora + s * 1000000LL : 0; } // chi arriva adesso riceve anche le ultime scritte
static void specchio(void *) { static char b[2200]; for (;;) { vTaskDelay(pdMS_TO_TICKS(100)); if (esp_timer_get_time() > specchioFino || !inRete()) { nuova = 0; continue; }
  for (int i = 4; i >= 0; i--) if (nuova >> i & 1) { b[0] = 0; { Presa p; nuova = nuova & ~(1 << i); if (copia[i]) snprintf(b, sizeof b, "%s", copia[i]); } if (*b && strlen(b) < sizeof b - 1) manda(b); }
  { Presa p; snprintf(b, sizeof b, "%s", k3_vivo()); } manda(b); } }
void comanda(const char *j) { { Presa p; k3_cmd(j); } copiaDi(j); }
void scritta(const char *t, int ms) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "t", "schermo"); cJSON_AddStringToObject(o, "testo", t); cJSON_AddNumberToObject(o, "ms", ms); char *j = cJSON_PrintUnformatted(o); if (j) { comanda(j); free(j); } cJSON_Delete(o); }

// ---- espansore TCA9555: reset dello schermo, amplificatore, tasti
i2c_master_bus_handle_t busI2C = nullptr; static i2c_master_dev_handle_t esp = nullptr; static uint16_t usc = 0, dir = 0xffff; // dir: 1 = ingresso
static void scrivi16(uint8_t reg, uint16_t v) { uint8_t b[3] = {reg, (uint8_t)v, (uint8_t)(v >> 8)}; if (esp) i2c_master_transmit(esp, b, 3, 50); }
void espansore(int p, bool alto) { usc = alto ? usc | 1 << p : usc & ~(1 << p); dir &= ~(1 << p); scrivi16(2, usc); scrivi16(6, dir); }
bool tasto(int p) { uint8_t r = 0, b[2]; return esp && i2c_master_transmit_receive(esp, &r, 1, b, 2, 50) == ESP_OK && !((b[0] | b[1] << 8) >> p & 1); }
static bool i2c() {
  i2c_master_bus_config_t c = {}; c.i2c_port = I2C_NUM_0; c.sda_io_num = (gpio_num_t)P_SDA; c.scl_io_num = (gpio_num_t)P_SCL; c.clk_source = I2C_CLK_SRC_DEFAULT; c.glitch_ignore_cnt = 7; c.flags.enable_internal_pullup = true; if (i2c_new_master_bus(&c, &busI2C) != ESP_OK) return false;
  if (i2c_master_probe(busI2C, 0x20, 100) != ESP_OK) return false; i2c_device_config_t d = {}; d.dev_addr_length = I2C_ADDR_BIT_LEN_7; d.device_address = 0x20; d.scl_speed_hz = 400000; return i2c_master_bus_add_device(busI2C, &d, &esp) == ESP_OK;
}

// ---- la vita: il motore pensa e il corpo si muove, 100 volte al secondo
extern const char *avvisoRete;
static void vita(void *) {
  int64_t prima = esp_timer_get_time(); TickType_t giro = xTaskGetTickCount(); int n = 0; for (;;) {
    vTaskDelayUntil(&giro, pdMS_TO_TICKS(10)); int64_t ora = esp_timer_get_time(); float ms = (ora - prima) / 1000.f; prima = ora; if (ms > 60) ms = 60; char m[230] = "";
    { Presa p; k3_tick(ms); if (n % 3 == 0) k3_mic(staSentendo ? 0 : livelloMic * 6 > 1 ? 1 : livelloMic * 6); const char *q = k3_msg(); if (*q) snprintf(m, sizeof m, "%s", q); } corpoPasso(ms); if (*m) manda(m);
    if (n % 100 == 0) { time_t t = time(nullptr); if (t > 1700000000) { struct tm l; localtime_r(&t, &l); Presa p; k3_ora(l.tm_hour, l.tm_min, l.tm_sec); } }
    if (n % 4 == 1) luciPasso();
    if (n % 5 == 2) { static bool giu = false; bool g = tasto(EX_TASTO2); if (g && !giu) ascoltaAdesso(); giu = g; }
    if (n % 6000 == 5999 && avvisoRete) comanda(avvisoRete); n++;
  }
}

// ---- presa USB: installazione, regolazione dei servo e prove. Una riga JSON per volta
static bool pezzi[5]; // schermo, audio, corpo, espansore, luci
static void stato() { printf("K3> {\"t\":\"stato\",\"v\":\"%s\",\"rete\":%d,\"app\":%d,\"schermo\":%d,\"audio\":%d,\"corpo\":%d,\"espansore\":%d,\"luci\":%d,\"fps\":%d,\"mic\":%.4f,\"vicino\":%d,\"zeroG\":%d,\"zeroI\":%d,\"versoG\":%d,\"versoI\":%d,\"gira180\":%d,\"libera\":%u,\"libera2\":%u}\n", versione(), retiNumero(), inRete(), pezzi[0], pezzi[1], pezzi[2], pezzi[3], pezzi[4], immaginiAlSecondo, livelloMic, presenza(600), conf.zeroG, conf.zeroI, conf.versoG, conf.versoI, conf.gira180, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM)); }
bool usbRiga(const char *r) {
  cJSON *o = cJSON_Parse(r); if (!cJSON_IsObject(o)) { cJSON_Delete(o); return false; } auto S = [&](const char *k) { cJSON *v = cJSON_GetObjectItem(o, k); return cJSON_IsString(v) ? v->valuestring : nullptr; }; auto N = [&](const char *k, int &d) { cJSON *v = cJSON_GetObjectItem(o, k); if (cJSON_IsNumber(v)) d = v->valueint; }; const char *t = S("t"); if (!t) t = "";
  if (!strcmp(t, "stato")) stato();
  else if (!strcmp(t, "installa")) { if (S("server")) snprintf(conf.server, sizeof conf.server, "%s", S("server")); if (S("chiave")) snprintf(conf.chiave, sizeof conf.chiave, "%s", S("chiave")); if (S("rete")) reteAggiungi(S("rete"), S("password") ? S("password") : ""); memoriaSalva(); printf("K3> {\"t\":\"salvato\"}\n"); fflush(stdout); vTaskDelay(pdMS_TO_TICKS(300)); esp_restart(); }
  else if (!strcmp(t, "regola")) { N("zeroG", conf.zeroG); N("zeroI", conf.zeroI); N("versoG", conf.versoG); N("versoI", conf.versoI); N("versoR", conf.versoR); N("gira180", conf.gira180); cJSON *u = cJSON_GetObjectItem(o, "usGrado"); if (cJSON_IsNumber(u) && u->valuedouble > 5 && u->valuedouble < 15) conf.usGrado = (float)u->valuedouble; cJSON *l = cJSON_GetObjectItem(o, "led"); if (cJSON_IsArray(l) && cJSON_GetArraySize(l) == K3_LED) { int usati = 0; uint8_t c[K3_LED]; for (int i = 0; i < K3_LED; i++) { int v = cJSON_GetArrayItem(l, i)->valueint; if (v < 0 || v >= K3_LED) v = 0; c[i] = (uint8_t)v; usati |= 1 << v; } if (usati == (1 << K3_LED) - 1) memcpy(conf.led, c, sizeof c); } memoriaSalva(); stato(); }
  else if (!strcmp(t, "led")) { int n = -1; N("n", n); luceProva(n >= K3_LED ? -1 : n); }
  else if (!strcmp(t, "ascoltami")) ascoltaAdesso(); else comanda(r); cJSON_Delete(o); return true;
}
static void usb(void *) { static char b[1100]; int n = 0; for (;;) { char c; if (usb_serial_jtag_read_bytes(&c, 1, portMAX_DELAY) != 1) continue; if (c == '\n' || c == '\r') { b[n] = 0; if (n) usbRiga(b); n = 0; } else if (n < (int)sizeof b - 1) b[n++] = c; } }

#ifdef K3_PROVA // nel simulatore della scheda non ci sono Wi-Fi, schermo e codec: si prova il motore, con i suoi compiti e la sua memoria
static volatile int giri = 0; static void provaVita(void *) { static int16_t a[240]; for (;;) { { Presa p; k3_tick(10); k3_audio(a, 240, FREQ); k3_msg(); } giri++; vTaskDelay(1); } }
static void prova(void *) {
  const char *S[] = {"plancia", "campo", "onda", "sfera", "ottiche", "iride", "buconero", "nebulosa"}, *C[] = {"{\"t\":\"timer\",\"sec\":60,\"nome\":\"PASTA\"}", "{\"t\":\"scheda\",\"tipo\":\"dado\",\"n\":20,\"val\":\"17\",\"ms\":4000}", "{\"t\":\"cuore\",\"testo\":\"Ti voglio bene\",\"ms\":4000}", "{\"t\":\"suono\",\"frase\":[\"ciao\",\"felice\",\"wow\"]}", "{\"t\":\"dormi\"}"};
  for (auto s : S) { char b[80]; snprintf(b, sizeof b, "{\"t\":\"config\",\"stile\":\"%s\"}", s); comanda(b); vTaskDelay(pdMS_TO_TICKS(300)); int64_t t = esp_timer_get_time(); long somma = 0; for (int i = 0; i < 5; i++) k3_disegna(); for (int i = 0; i < K3_W * K3_H; i++) somma += k3_fb()[i]; printf("PROVA %s %lld us, luce %ld\n", s, (esp_timer_get_time() - t) / 5, somma); }
  comanda("{\"t\":\"config\",\"stile\":\"plancia\"}"); for (auto c : C) { comanda(c); for (int i = 0; i < 6; i++) { k3_disegna(); vTaskDelay(pdMS_TO_TICKS(120)); } }
  printf("PROVA giri %d, pila disegno %u, veloce %u, esterna %u\n", giri, (unsigned)uxTaskGetStackHighWaterMark(nullptr), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM)); printf("PROVA FINITA\n"); vTaskDelete(nullptr);
}
extern "C" void app_main(void) { motore = xSemaphoreCreateRecursiveMutex(); memoriaInizia(); k3_init(7); cuoreRicorda(); usbRiga("{\"t\":\"schermo\",\"testo\":\"Prova\"}"); ascoltoInizia(); xTaskCreatePinnedToCore(provaVita, "vita", 8000, nullptr, 12, nullptr, 0); xTaskCreatePinnedToCore(prova, "schermo", 14000, nullptr, 4, nullptr, 1); }
#else
extern "C" void app_main(void) {
  motore = xSemaphoreCreateRecursiveMutex(); usb_serial_jtag_driver_config_t u = {}; u.tx_buffer_size = 1024; u.rx_buffer_size = 1024; if (usb_serial_jtag_driver_install(&u) == ESP_OK) usb_serial_jtag_vfs_use_driver();
  memoriaInizia(); k3_init(esp_random()); cuoreRicorda(); pezzi[3] = i2c(); pezzi[0] = schermoInizia(); pezzi[2] = corpoInizia(); pezzi[4] = luciInizia(); pezzi[1] = audioInizia(); ascoltoInizia(); // se un pezzo manca, il resto funziona lo stesso
  xTaskCreatePinnedToCore(vita, "vita", 8000, nullptr, 12, nullptr, 0); xTaskCreatePinnedToCore(usb, "usb", 8000, nullptr, 3, nullptr, 0); xTaskCreatePinnedToCore(specchio, "specchio", 5000, nullptr, 2, nullptr, 0); reteInizia(); stato();
  for (int i = 1;; i++) { vTaskDelay(pdMS_TO_TICKS(60000)); if (i % 10 == 0) cuoreSalva(); }
}
#endif
