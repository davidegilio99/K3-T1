// Wi-Fi, collegamento con l'app (wss), cervello online e aggiornamenti.
#include "scheda.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_http_server.h"
#include "esp_ota_ops.h"
#include "esp_crt_bundle.h"
#include "esp_websocket_client.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static volatile bool ip = false, filoSu = false, portale = false, agg = false; static esp_websocket_client_handle_t filo = nullptr; static httpd_handle_t web = nullptr;
bool inRete(void) { return ip && filoSu; }
const char *versione(void) { return esp_app_get_description()->version; }
void manda(const char *j) { if (filoSu && filo) esp_websocket_client_send_text(filo, j, (int)strlen(j), pdMS_TO_TICKS(300)); }
static const char *campo(cJSON *o, const char *k) { cJSON *v = cJSON_GetObjectItem(o, k); return cJSON_IsString(v) ? v->valuestring : ""; }
static int intero(cJSON *o, const char *k, int d) { cJSON *v = cJSON_GetObjectItem(o, k); return cJSON_IsNumber(v) ? v->valueint : cJSON_IsBool(v) ? cJSON_IsTrue(v) : d; }

// ---- messaggi dall'app
static void arriva(const char *t) {
  cJSON *o = cJSON_Parse(t); const char *k = o ? campo(o, "t") : "";
  if (!strcmp(k, "aggiorna")) aggiorna(); else if (!strcmp(k, "ascoltami")) ascoltaAdesso(); else if (!strcmp(k, "orecchie")) { conf.voce = intero(o, "on", 0) > 0; memoriaSalva(); }
  else if (*k && strcmp(k, "chi") && strcmp(k, "cambiato") && strcmp(k, "avviso") && strcmp(k, "casa")) comanda(t);
  cJSON_Delete(o);
}
static void sulFilo(void *, esp_event_base_t, int32_t id, void *d) {
  static char *b = nullptr; if (!b) b = (char *)heap_caps_malloc(8200, MALLOC_CAP_SPIRAM); auto *e = (esp_websocket_event_data_t *)d;
  if (id == WEBSOCKET_EVENT_CONNECTED) { filoSu = true; char j[120]; snprintf(j, sizeof j, "{\"t\":\"sono\",\"v\":\"%s\",\"voce\":%d}", versione(), conf.voce); manda(j); esp_ota_mark_app_valid_cancel_rollback(); }
  else if (id == WEBSOCKET_EVENT_DISCONNECTED || id == WEBSOCKET_EVENT_CLOSED) filoSu = false;
  else if (id == WEBSOCKET_EVENT_DATA && (e->op_code == 1 || e->op_code == 0) && b && e->payload_len < 8192 && e->payload_offset + e->data_len < 8192) { memcpy(b + e->payload_offset, e->data_ptr, e->data_len); if (e->payload_offset + e->data_len >= e->payload_len) { b[e->payload_len] = 0; arriva(b); } }
}
static void filoApri() {
  if (filo || !*conf.server || !*conf.chiave) return; static char uri[128], testa[160]; snprintf(uri, sizeof uri, "wss://%s/api/filo", conf.server); snprintf(testa, sizeof testa, "Authorization: Bearer %s\r\nX-Ruolo: k3\r\n", conf.chiave);
  esp_websocket_client_config_t c = {}; c.uri = uri; c.headers = testa; c.crt_bundle_attach = esp_crt_bundle_attach; c.buffer_size = 4096; c.task_stack = 8192; c.reconnect_timeout_ms = 6000; c.network_timeout_ms = 10000; c.ping_interval_sec = 20; c.pingpong_timeout_sec = 50;
  filo = esp_websocket_client_init(&c); if (!filo) return; esp_websocket_register_events(filo, WEBSOCKET_EVENT_ANY, sulFilo, nullptr); esp_websocket_client_start(filo);
}

// ---- voce al cervello: WAV mono a 16 kHz, la risposta contiene i comandi già pronti
void inviaVoce(const int16_t *pcm, int n, bool chiamato) {
  if (!inRete()) { if (!chiamato) scritta("Non sono in rete", 3500); return; } if (!chiamato) comanda("{\"t\":\"pensa\",\"on\":1}");
  char u[140], a[110]; snprintf(u, sizeof u, "https://%s/api/ascolta%s", conf.server, chiamato ? "?chiamato" : ""); snprintf(a, sizeof a, "Bearer %s", conf.chiave);
  esp_http_client_config_t c = {}; c.url = u; c.method = HTTP_METHOD_POST; c.crt_bundle_attach = esp_crt_bundle_attach; c.timeout_ms = 60000; c.buffer_size = 2048; c.buffer_size_tx = 2048; esp_http_client_handle_t h = esp_http_client_init(&c); if (!h) return;
  esp_http_client_set_header(h, "Authorization", a); esp_http_client_set_header(h, "Content-Type", "audio/wav"); uint32_t dati = (uint32_t)n * 2, t[11] = {0x46464952, 36 + dati, 0x45564157, 0x20746d66, 16, 0x00010001, 16000, 32000, 0x00100002, 0x61746164, dati};
  bool ok = false; if (esp_http_client_open(h, (int)(44 + dati)) == ESP_OK && esp_http_client_write(h, (const char *)t, 44) == 44) {
    uint32_t p = 0; while (p < dati) { int k = esp_http_client_write(h, (const char *)pcm + p, (int)(dati - p > 4096 ? 4096 : dati - p)); if (k <= 0) break; p += k; }
    if (p == dati && esp_http_client_fetch_headers(h) >= 0) {
      const int MAX = 48000; char *r = (char *)heap_caps_malloc(MAX + 1, MALLOC_CAP_SPIRAM); int m = 0, k; while (r && m < MAX && (k = esp_http_client_read(h, r + m, MAX - m)) > 0) m += k; int stato = esp_http_client_get_status_code(h);
      if (r) { r[m] = 0; cJSON *o = cJSON_Parse(r); cJSON *fw = o ? cJSON_GetObjectItem(o, "fw") : nullptr, *x;
        if (stato == 200 && cJSON_IsArray(fw)) { ok = true; cJSON_ArrayForEach(x, fw) { char *j = cJSON_PrintUnformatted(x); if (j) { comanda(j); free(j); } } } else if (stato == 200) { ok = true; if (!chiamato) comanda("{\"t\":\"pensa\",\"on\":0}"); } // non era per lui, o non ha sentito parole
        else if (o && !chiamato) { comanda("{\"t\":\"pensa\",\"on\":0}"); scritta(stato == 401 ? "Chiave da aggiornare" : campo(o, "errore"), 5000); ok = true; } cJSON_Delete(o); free(r); }
    }
  }
  esp_http_client_cleanup(h); if (!ok && !chiamato) { comanda("{\"t\":\"pensa\",\"on\":0}"); comanda("{\"t\":\"testa\",\"mossa\":\"dubbio\"}"); comanda("{\"t\":\"suono\",\"frase\":[\"errore\"]}"); }
}

// ---- aggiornamento: si scarica dall'app. Se il programma nuovo non riesce a collegarsi, al riavvio torna quello di prima
static void aggiornando(void *) {
  char u[140]; snprintf(u, sizeof u, "https://%s/firmware/k3.bin", conf.server); esp_http_client_config_t c = {}; c.url = u; c.crt_bundle_attach = esp_crt_bundle_attach; c.timeout_ms = 20000; c.keep_alive_enable = true; esp_https_ota_config_t o = {}; o.http_config = &c;
  esp_https_ota_handle_t h = nullptr; bool ok = false; int ultimo = -1;
  if (esp_https_ota_begin(&o, &h) == ESP_OK) { int tot = esp_https_ota_get_image_size(h); esp_err_t e; while ((e = esp_https_ota_perform(h)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) { int p = tot > 0 ? (int)(100LL * esp_https_ota_get_image_len_read(h) / tot) : 0; if (p / 4 != ultimo) { ultimo = p / 4; char j[160]; snprintf(j, sizeof j, "{\"t\":\"scheda\",\"tipo\":\"anello\",\"tit\":\"AGGIORNAMENTO\",\"val\":\"%d%%\",\"sub\":\"Non staccarmi\",\"p\":%.2f,\"ms\":20000}", p, p / 100.f); comanda(j); } }
    ok = e == ESP_OK && esp_https_ota_is_complete_data_received(h); if (ok) ok = esp_https_ota_finish(h) == ESP_OK; else esp_https_ota_abort(h); }
  manda(ok ? "{\"t\":\"aggiornato\",\"ok\":1}" : "{\"t\":\"aggiornato\",\"ok\":0}"); if (ok) { cuoreSalva(); scritta("Mi riavvio", 3000); vTaskDelay(pdMS_TO_TICKS(1500)); esp_restart(); } scritta("Aggiornamento non riuscito", 5000); agg = false; vTaskDelete(nullptr);
}
void aggiorna(void) { if (agg || !ip) return; agg = true; if (xTaskCreatePinnedToCore(aggiornando, "aggiorna", 9000, nullptr, 5, nullptr, 0) != pdPASS) agg = false; }

// ---- senza una rete nota: K3 apre la sua, con una paginetta dove scegliere il Wi-Fi
static void decodifica(char *s) { char *o = s; for (; *s; s++) if (*s == '+') *o++ = ' '; else if (*s == '%' && s[1] && s[2]) { char x[3] = {s[1], s[2], 0}; *o++ = (char)strtol(x, nullptr, 16); s += 2; } else *o++ = *s; *o = 0; }
static void prendiCampo(const char *q, const char *k, char *o, size_t n) { *o = 0; size_t l = strlen(k); for (const char *p = q; p && *p; p = strchr(p, '&') ? strchr(p, '&') + 1 : nullptr) if (!strncmp(p, k, l) && p[l] == '=') { size_t i = 0; for (p += l + 1; *p && *p != '&' && i < n - 1; p++) o[i++] = *p; o[i] = 0; decodifica(o); return; } }
static void sicuro(httpd_req_t *r, const char *s) { for (; *s; s++) { char b[7]; int n = strchr("<>&\"'", *s) ? snprintf(b, sizeof b, "&#%d;", *s) : (b[0] = *s, 1); httpd_resp_send_chunk(r, b, n); } }
static esp_err_t pagina(httpd_req_t *r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8"); httpd_resp_sendstr_chunk(r, "<!doctype html><meta name=viewport content='width=device-width'><title>K3-T1</title><style>body{font:18px system-ui;margin:0 auto;padding:24px;max-width:420px;background:#f4f1e9;color:#222}input,select,button{font:inherit;width:100%;box-sizing:border-box;padding:12px;margin:6px 0 16px;border:1px solid #bbb;border-radius:6px;background:#fff}button{background:#1f5fd6;color:#fff;border:0;font-weight:600}</style><h1>K3-T1</h1><p>Scegli il Wi-Fi a cui collegarmi.</p><form method=post action=/salva><label>Rete<input name=n list=l required autocapitalize=off autocorrect=off></label><datalist id=l>");
  wifi_scan_config_t s = {}; uint16_t n = 20; auto *a = (wifi_ap_record_t *)calloc(20, sizeof(wifi_ap_record_t)); if (a && esp_wifi_scan_start(&s, true) == ESP_OK && esp_wifi_scan_get_ap_records(&n, a) == ESP_OK) for (int i = 0; i < n; i++) if (a[i].ssid[0]) { httpd_resp_sendstr_chunk(r, "<option value=\""); sicuro(r, (char *)a[i].ssid); httpd_resp_sendstr_chunk(r, "\">"); } free(a);
  httpd_resp_sendstr_chunk(r, "</datalist><label>Password<input name=p type=password></label><button>Collegati</button></form><p>Hotspot dell'iPhone: accendi Massimizza compatibilità.</p>"); return httpd_resp_sendstr_chunk(r, nullptr);
}
static esp_err_t salva(httpd_req_t *r) {
  char b[400]; int n = r->content_len < (int)sizeof b - 1 ? httpd_req_recv(r, b, r->content_len) : -1; if (n <= 0) return ESP_FAIL; b[n] = 0; char nome[100], pass[200]; prendiCampo(b, "n", nome, sizeof nome); prendiCampo(b, "p", pass, sizeof pass); reteAggiungi(nome, pass);
  httpd_resp_set_type(r, "text/html; charset=utf-8"); httpd_resp_sendstr(r, "<meta name=viewport content='width=device-width'><body style='font:18px system-ui;padding:24px'>Fatto. Mi riavvio e provo a collegarmi: se non ci riesco riapro la mia rete."); vTaskDelay(pdMS_TO_TICKS(1200)); esp_restart(); return ESP_OK;
}
static void apriPortale() {
  if (portale) return; portale = true; char p[9]; snprintf(p, sizeof p, "%08u", (unsigned)(esp_random() % 100000000)); wifi_config_t c = {}; strcpy((char *)c.ap.ssid, "K3-T1"); strcpy((char *)c.ap.password, p); c.ap.max_connection = 2; c.ap.authmode = WIFI_AUTH_WPA2_PSK;
  esp_wifi_set_mode(WIFI_MODE_APSTA); esp_wifi_set_config(WIFI_IF_AP, &c); httpd_config_t h = HTTPD_DEFAULT_CONFIG(); h.stack_size = 8192; if (httpd_start(&web, &h) != ESP_OK) return;
  httpd_uri_t a = {}; a.uri = "/"; a.method = HTTP_GET; a.handler = pagina; httpd_register_uri_handler(web, &a); a.uri = "/salva"; a.method = HTTP_POST; a.handler = salva; httpd_register_uri_handler(web, &a);
  char t[260]; snprintf(t, sizeof t, "{\"t\":\"scheda\",\"tipo\":\"lista\",\"tit\":\"COLLEGAMI AL WI-FI\",\"v\":\"Rete|K3-T1|0;Password|%s|0;Poi apri|192.168.4.1|0\",\"ms\":60000}", p); static char *fisso; free(fisso); fisso = strdup(t); extern const char *avvisoRete; avvisoRete = fisso; comanda(t);
}
const char *avvisoRete = nullptr; // finché il portale è aperto, main la rimette sullo schermo

static void sulWifi(void *, esp_event_base_t b, int32_t id, void *) { if (b == IP_EVENT && id == IP_EVENT_STA_GOT_IP) ip = true; else if (b == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) { ip = false; } }
static bool provaRete() { // la rete nota con il segnale più forte
  wifi_scan_config_t s = {}; if (esp_wifi_scan_start(&s, true) != ESP_OK) return false; uint16_t n = 24; auto *a = (wifi_ap_record_t *)calloc(n, sizeof(wifi_ap_record_t)); if (!a) return false; esp_wifi_scan_get_ap_records(&n, a); wifi_config_t c = {}; bool c1 = false;
  for (int i = 0; i < n && !c1; i++) for (int k = 0; k < retiNumero(); k++) { char nome[33], pass[65]; rete(k, nome, sizeof nome, pass, sizeof pass); if (!strcmp(nome, (char *)a[i].ssid)) { strncpy((char *)c.sta.ssid, nome, 32); strncpy((char *)c.sta.password, pass, 64); c1 = true; break; } } free(a); if (!c1) return false; // l'elenco arriva già dal più forte
  esp_wifi_disconnect(); esp_wifi_set_config(WIFI_IF_STA, &c); esp_wifi_connect(); for (int i = 0; i < 150 && !ip; i++) vTaskDelay(pdMS_TO_TICKS(100)); return ip;
}
static void vita(void *) {
  int falliti = 0; int64_t persa = 0; for (;;) {
    if (!ip) { if (!persa) persa = esp_timer_get_time(); if (provaRete()) { falliti = 0; persa = 0; filoApri(); if (portale) { portale = false; avvisoRete = nullptr; httpd_stop(web); esp_wifi_set_mode(WIFI_MODE_STA); scritta("Sono in rete", 3000); } } else if (++falliti >= 3 || !retiNumero()) apriPortale(); vTaskDelay(pdMS_TO_TICKS(portale ? 60000 : 5000)); }
    else { persa = 0; filoApri(); vTaskDelay(pdMS_TO_TICKS(2000)); }
  }
}
static void rimedio(void *) { // programma nuovo che in 5 minuti non si collega: si torna al precedente
  esp_ota_img_states_t s; if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) != ESP_OK || s != ESP_OTA_IMG_PENDING_VERIFY) { vTaskDelete(nullptr); return; }
  vTaskDelay(pdMS_TO_TICKS(300000)); if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) esp_ota_mark_app_invalid_rollback_and_reboot(); vTaskDelete(nullptr);
}
void reteInizia(void) {
  esp_netif_init(); esp_event_loop_create_default(); esp_netif_create_default_wifi_sta(); esp_netif_create_default_wifi_ap(); wifi_init_config_t w = WIFI_INIT_CONFIG_DEFAULT(); if (esp_wifi_init(&w) != ESP_OK) return; esp_wifi_set_storage(WIFI_STORAGE_RAM);
  esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, sulWifi, nullptr); esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, sulWifi, nullptr); esp_wifi_set_mode(WIFI_MODE_STA); esp_wifi_start(); esp_wifi_set_ps(WIFI_PS_NONE);
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset(); esp_sntp_config_t t = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org"); esp_netif_sntp_init(&t);
  xTaskCreatePinnedToCore(vita, "rete", 8000, nullptr, 4, nullptr, 0); xTaskCreatePinnedToCore(rimedio, "rimedio", 4000, nullptr, 2, nullptr, 0);
}
