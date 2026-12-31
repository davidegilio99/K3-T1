// I sette LED WS2812 della scheda, dietro il petto. Che cosa fanno lo decide il motore (k3_luci); conf.led dice quale LED sta in ogni posto.
#include "scheda.h"
#include "led_strip.h"
static led_strip_handle_t s = nullptr; static volatile int sola = -1; static volatile int fino = 0;
void luceProva(int n) { sola = n; fino = n < 0 ? 0 : 1500; } // accende un solo LED, per scoprire dov'è: si spegne da sola dopo circa un minuto
void luciPasso(void) { // 25 volte al secondo
  if (!s) return; uint8_t c[K3_LED * 3]; { Presa p; const uint8_t *q = k3_luci(); for (int i = 0; i < K3_LED * 3; i++) c[i] = q[i]; } if (sola >= 0 && --fino <= 0) sola = -1;
  for (int i = 0; i < K3_LED; i++) { if (sola >= 0) led_strip_set_pixel(s, i, i == sola ? 40 : 0, i == sola ? 40 : 0, i == sola ? 40 : 0); else led_strip_set_pixel(s, conf.led[i] % K3_LED, c[i * 3], c[i * 3 + 1], c[i * 3 + 2]); } led_strip_refresh(s);
}
bool luciInizia(void) {
  led_strip_config_t c = {}; c.strip_gpio_num = P_LUCI; c.max_leds = K3_LED; c.led_model = LED_MODEL_WS2812; c.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB; led_strip_rmt_config_t r = {}; r.resolution_hz = 10 * 1000 * 1000;
  if (led_strip_new_rmt_device(&c, &r, &s) != ESP_OK) { s = nullptr; return false; } led_strip_clear(s); return true;
}
