// I due servo della testa e il radar HLK-LD2450.
#include "scheda.h"
#include "driver/ledc.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include <math.h>
static float stretto(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static void servo(ledc_channel_t c, float gradi) { float us = stretto(1500 + gradi * conf.usGrado, 500, 2500); ledc_set_duty(LEDC_LOW_SPEED_MODE, c, (uint32_t)(us / 20000 * 16384)); ledc_update_duty(LEDC_LOW_SPEED_MODE, c); } // 50 Hz, 14 bit
static int64_t visto = -100000000; static float dove = 0, quanto = 100;
bool presenza(float cm) { return esp_timer_get_time() - visto < 3000000 && quanto <= cm; }
static int segno(uint8_t a, uint8_t b) { int v = (b & 0x7f) << 8 | a; return b & 0x80 ? v : -v; }
static void radar() { // 256000 baud: AA FF 03 00, tre persone da 8 byte e 55 CC
  static uint8_t b[30], r[128]; static int n = 0; int k; while ((k = uart_read_bytes(UART_NUM_1, r, sizeof r, 0)) > 0) for (int i = 0; i < k; i++) {
    static const uint8_t T[4] = {0xAA, 0xFF, 0x03, 0x00}; uint8_t c = r[i]; if (n < 4 && c != T[n]) { n = c == T[0]; b[0] = c; continue; } b[n++] = c; if (n < 30) continue; n = 0; if (b[28] != 0x55 || b[29] != 0xCC) continue;
    float meglio = 1e9f, g = 0; for (int q = 0; q < 3; q++) { const uint8_t *p = b + 4 + q * 8; float x = segno(p[0], p[1]), y = segno(p[2], p[3]), d = sqrtf(x * x + y * y); if (y > 50 && d < meglio) { meglio = d; g = atan2f(x, y) * 57.29578f * conf.versoR; } }
    bool c1 = meglio < 6000; if (c1) { visto = esp_timer_get_time(); dove = g; quanto = meglio / 10; } Presa p; k3_radar(c1, dove, quanto);
  }
}
void corpoPasso(float ms) { // ogni 10 ms, dal compito che fa vivere il motore. All'inizio la testa raggiunge piano la posizione voluta
  radar(); float g, i; { Presa p; g = k3_gira(); i = k3_inclina(); } static float piano = 0; piano = stretto(piano + ms / 2500, 0, 1); float k = piano * piano * (3 - 2 * piano);
  servo(LEDC_CHANNEL_0, stretto(g, -90, 90) * k * conf.versoG + conf.zeroG); servo(LEDC_CHANNEL_1, stretto(i, -K3_GIU, K3_SU) * k * conf.versoI + conf.zeroI);
}
bool corpoInizia(void) {
  ledc_timer_config_t t = {}; t.speed_mode = LEDC_LOW_SPEED_MODE; t.duty_resolution = LEDC_TIMER_14_BIT; t.timer_num = LEDC_TIMER_0; t.freq_hz = 50; t.clk_cfg = LEDC_AUTO_CLK; if (ledc_timer_config(&t) != ESP_OK) return false;
  const int P[2] = {P_GIRA, P_INCLINA}, Z[2] = {conf.zeroG, conf.zeroI}; for (int i = 0; i < 2; i++) { ledc_channel_config_t c = {}; c.gpio_num = P[i]; c.speed_mode = LEDC_LOW_SPEED_MODE; c.channel = (ledc_channel_t)i; c.timer_sel = LEDC_TIMER_0; c.duty = (uint32_t)((1500 + Z[i] * conf.usGrado) / 20000 * 16384); if (ledc_channel_config(&c) != ESP_OK) return false; }
  uart_config_t u = {}; u.baud_rate = 256000; u.data_bits = UART_DATA_8_BITS; u.parity = UART_PARITY_DISABLE; u.stop_bits = UART_STOP_BITS_1; u.flow_ctrl = UART_HW_FLOWCTRL_DISABLE; u.source_clk = UART_SCLK_DEFAULT;
  return uart_driver_install(UART_NUM_1, 1024, 0, 0, nullptr, 0) == ESP_OK && uart_param_config(UART_NUM_1, &u) == ESP_OK && uart_set_pin(UART_NUM_1, UART_PIN_NO_CHANGE, P_RADAR, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) == ESP_OK;
}
