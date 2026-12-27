// K3-T1, testa: XIAO ESP32S3 Sense. Telecamera in diretta verso l'app e servo della testa.
//
// Arduino IDE: scheda "XIAO_ESP32S3", PSRAM "OPI PSRAM", libreria "WebSockets" di Markus Sattler.
// Copiare segreti.esempio.h in segreti.h e riempirlo. Caricare PRIMA del montaggio.
// Non ancora provato su una scheda vera.
//
// Si collega a wss://SERVER/api/filo con il ruolo "occhio". Riceve {"t":"camera","on":true|false} e {"t":"testa","gira":-90..90,"inclina":-20..20}.
// La telecamera è spenta finché nessuno guarda, e si spegne se cade il collegamento.
#include <WiFi.h>
#include <WiFiMulti.h>
#include <WebSocketsClient.h>
#include <esp_camera.h>
#include <esp_crt_bundle.h>
#include <time.h>
#include "segreti.h"

// ---- da regolare dopo il montaggio
static const bool CAPOVOLTA = false, SPECCHIATA = false; // se l'immagine è girata
static const int VERSO_GIRA = 1, VERSO_INCLINA = 1;      // -1 se un servo va al contrario
static const int ZERO_GIRA = 0, ZERO_INCLINA = 0;        // gradi, per centrare la testa
static const int IMMAGINI_AL_SECONDO = 10;
static const int QUALITA = 14;                           // 10 migliore e più pesante, 20 leggera
static const float GRADI_AL_SECONDO = 90;                // velocità massima della testa
// ---- piedini (hardware/pezzi-e-piedini.md)
static const int P_GIRA = D0, P_INCLINA = D1;
static const int GIRA_MAX = 90, INCLINA_MAX = 20;        // oltre, la testa tocca il collo

static WiFiMulti wifi;
static WebSocketsClient filo;
static bool collegato = false, accesa = false;
static float gira = 0, inclina = 0, versoGira = 0, versoInclina = 0;
static uint32_t ultimaImmagine = 0, ultimoPasso = 0, ultimoComando = 0;

// ---- servo: 50 Hz, 14 bit. 1500 us al centro, circa 11 us per grado: da tarare sul servo vero
static void servo(int piedino, float gradi) {
  float us = 1500 + gradi * 11.1f;
  if (us < 500) us = 500; if (us > 2500) us = 2500;
  ledcWrite(piedino, (uint32_t)(us / 20000.0f * 16383));
}
static float limita(float v, float m) { return v < -m ? -m : v > m ? m : v; }
static float avvicina(float da, float a, float passo) { return a > da + passo ? da + passo : a < da - passo ? da - passo : a; }
static void muovi() {
  uint32_t ora = millis(); float dt = (ora - ultimoPasso) / 1000.0f; if (dt < .02f) return; ultimoPasso = ora; if (dt > .1f) dt = .1f;
  gira = avvicina(gira, versoGira, GRADI_AL_SECONDO * dt); inclina = avvicina(inclina, versoInclina, GRADI_AL_SECONDO * .5f * dt);
  servo(P_GIRA, limita(gira, GIRA_MAX) * VERSO_GIRA + ZERO_GIRA); servo(P_INCLINA, limita(inclina, INCLINA_MAX) * VERSO_INCLINA + ZERO_INCLINA);
}

// ---- telecamera: piedini interni della XIAO ESP32S3 Sense
static bool accendi() {
  if (accesa) return true;
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_7; c.ledc_timer = LEDC_TIMER_3; // lontani da quelli dei servo
  c.pin_d0 = 15; c.pin_d1 = 17; c.pin_d2 = 18; c.pin_d3 = 16; c.pin_d4 = 14; c.pin_d5 = 12; c.pin_d6 = 11; c.pin_d7 = 48;
  c.pin_xclk = 10; c.pin_pclk = 13; c.pin_vsync = 38; c.pin_href = 47; c.pin_sccb_sda = 40; c.pin_sccb_scl = 39; c.pin_pwdn = -1; c.pin_reset = -1;
  c.xclk_freq_hz = 20000000; c.pixel_format = PIXFORMAT_JPEG; c.frame_size = FRAMESIZE_VGA; c.jpeg_quality = QUALITA;
  c.fb_count = 2; c.fb_location = CAMERA_FB_IN_PSRAM; c.grab_mode = CAMERA_GRAB_LATEST;
  esp_err_t e = esp_camera_init(&c); if (e != ESP_OK) { Serial.printf("Telecamera: errore 0x%x\n", e); return false; }
  sensor_t *s = esp_camera_sensor_get(); if (s) { s->set_vflip(s, CAPOVOLTA); s->set_hmirror(s, SPECCHIATA); }
  accesa = true; Serial.println("Telecamera accesa"); return true;
}
static void spegni() { if (!accesa) return; esp_camera_deinit(); accesa = false; Serial.println("Telecamera spenta"); }
static void immagine() {
  uint32_t ora = millis(); if (!accesa || !collegato || ora - ultimaImmagine < 1000 / IMMAGINI_AL_SECONDO) return; ultimaImmagine = ora;
  camera_fb_t *f = esp_camera_fb_get(); if (!f) return;
  if (f->format == PIXFORMAT_JPEG && f->len < 150000) filo.sendBIN(f->buf, f->len);
  esp_camera_fb_return(f);
}

// ---- messaggi: oggetti piccoli e piatti, basta cercare il nome
static bool numero(const char *j, const char *nome, float &v) {
  char k[24]; snprintf(k, sizeof k, "\"%s\":", nome); const char *p = strstr(j, k); if (!p) return false;
  char *fine; const char *q = p + strlen(k); float x = strtof(q, &fine); if (fine == q || x != x) return false; v = x; return true;
}
static void messaggio(const char *j) {
  if (strstr(j, "\"t\":\"camera\"")) { if (strstr(j, "\"on\":true")) accendi(); else { spegni(); versoGira = versoInclina = 0; } }
  else if (strstr(j, "\"t\":\"testa\"")) { float g, i; if (numero(j, "gira", g) && numero(j, "inclina", i)) { versoGira = limita(g, GIRA_MAX); versoInclina = limita(i, INCLINA_MAX); ultimoComando = millis(); } }
}
static void evento(WStype_t tipo, uint8_t *dati, size_t n) {
  if (tipo == WStype_CONNECTED) { collegato = true; Serial.println("Collegato a K3"); }
  else if (tipo == WStype_DISCONNECTED) { collegato = false; spegni(); versoGira = versoInclina = 0; }
  else if (tipo == WStype_TEXT && n < 300) { char b[301]; memcpy(b, dati, n); b[n] = 0; messaggio(b); }
}

void setup() {
  Serial.begin(115200);
  ledcAttachChannel(P_GIRA, 50, 14, 0); ledcAttachChannel(P_INCLINA, 50, 14, 1); servo(P_GIRA, ZERO_GIRA); servo(P_INCLINA, ZERO_INCLINA);
  WiFi.mode(WIFI_STA); WiFi.setSleep(false); for (const Rete &r : RETI) wifi.addAP(r.nome, r.password);
  while (wifi.run(15000) != WL_CONNECTED) { Serial.println("Cerco il Wi-Fi"); delay(1000); }
  configTime(0, 0, "pool.ntp.org", "time.cloudflare.com"); for (int i = 0; i < 40 && time(nullptr) < 1700000000; i++) delay(250); // l'ora serve per controllare il certificato
  static String testate = String("Authorization: Bearer ") + CHIAVE + "\r\nX-Ruolo: occhio";
  filo.beginSslWithBundle(SERVER, 443, "/api/filo", NULL, 0, ""); // certificati già presenti nella scheda
  filo.setExtraHeaders(testate.c_str()); filo.onEvent(evento); filo.setReconnectInterval(4000); filo.enableHeartbeat(20000, 8000, 2);
}
void loop() {
  if (WiFi.status() != WL_CONNECTED) { collegato = false; spegni(); wifi.run(10000); }
  filo.loop(); muovi(); immagine();
  if (versoGira == 0 && versoInclina == 0) return; if (millis() - ultimoComando > 120000) versoGira = versoInclina = 0; // dimenticata girata: torna al centro
}
