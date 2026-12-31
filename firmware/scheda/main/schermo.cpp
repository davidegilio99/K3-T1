// Schermo ST7789V2 da 1,9 pollici, 320x170 in orizzontale. Disegna il motore, qui si colora e si manda a strisce.
#include "scheda.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
volatile int immaginiAlSecondo = 0;
enum { STRISCIA = 17 }; static esp_lcd_panel_handle_t lcd; static SemaphoreHandle_t libera; static uint16_t *BUF[2];
static bool IRAM_ATTR finita(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *) { BaseType_t s = pdFALSE; xSemaphoreGiveFromISR(libera, &s); return s == pdTRUE; }
static inline uint16_t c565(uint32_t c) { uint16_t v = (uint16_t)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F)); return (uint16_t)(v << 8 | v >> 8); }
static void disegna(void *) {
  static uint16_t T[2][256]; int n = 0, b = 0; int64_t da = esp_timer_get_time();
  for (;;) {
    int64_t t0 = esp_timer_get_time(); k3_disegna(); const uint8_t *f = k3_fb(), *g = k3_fb2(); bool piano = k3_piano(), due = k3_due();
    if (piano) for (int r = 0; r < 2; r++) for (int i = 0; i < 256; i++) T[r][i] = c565(due ? k3_colore(r, i, 0) : k3_tinta(r, i));
    for (int y = 0; y < K3_H; y += STRISCIA) {
      xSemaphoreTake(libera, portMAX_DELAY); uint16_t *o = BUF[b]; for (int j = y; j < y + STRISCIA; j++) { const uint8_t *p = f + j * K3_W, *q = g + j * K3_W; if (piano) { const uint16_t *t = T[j & 1]; for (int x = 0; x < K3_W; x++) *o++ = t[p[x]]; } else for (int x = 0; x < K3_W; x++) *o++ = c565(k3_colore(j, p[x], q[x])); }
      esp_lcd_panel_draw_bitmap(lcd, 0, y, K3_W, y + STRISCIA, BUF[b]); b ^= 1;
    }
    n++; int64_t t = esp_timer_get_time(); if (t - da > 2000000) { immaginiAlSecondo = (int)(n * 1000000LL / (t - da)); n = 0; da = t; }
    int resta = 33 - (int)((t - t0) / 1000); vTaskDelay(pdMS_TO_TICKS(resta > 1 ? resta : 1)); // al massimo 30 al secondo
  }
}
bool schermoInizia(void) {
  espansore(EX_LCD_RST, false); vTaskDelay(pdMS_TO_TICKS(20)); espansore(EX_LCD_RST, true); vTaskDelay(pdMS_TO_TICKS(130));
  spi_bus_config_t bus = {}; bus.sclk_io_num = P_LCD_CLK; bus.mosi_io_num = P_LCD_DIN; bus.miso_io_num = -1; bus.quadwp_io_num = -1; bus.quadhd_io_num = -1; bus.max_transfer_sz = K3_W * STRISCIA * 2; if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;
  libera = xSemaphoreCreateCounting(2, 2); esp_lcd_panel_io_handle_t io; esp_lcd_panel_io_spi_config_t c = {}; c.cs_gpio_num = (gpio_num_t)P_LCD_CS; c.dc_gpio_num = (gpio_num_t)P_LCD_DC; c.spi_mode = 0; c.pclk_hz = 40 * 1000 * 1000; c.trans_queue_depth = 4; c.lcd_cmd_bits = 8; c.lcd_param_bits = 8; c.on_color_trans_done = finita;
  if (esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &c, &io) != ESP_OK) return false;
  esp_lcd_panel_dev_config_t d = {}; d.reset_gpio_num = (gpio_num_t)-1; d.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB; d.bits_per_pixel = 16; if (esp_lcd_new_panel_st7789(io, &d, &lcd) != ESP_OK) return false;
  esp_lcd_panel_init(lcd); esp_lcd_panel_invert_color(lcd, true); esp_lcd_panel_swap_xy(lcd, true); esp_lcd_panel_mirror(lcd, conf.gira180, !conf.gira180); esp_lcd_panel_set_gap(lcd, 0, 35); // il vetro è 170 righe al centro di 240
  for (auto &b : BUF) { b = (uint16_t *)heap_caps_calloc(K3_W * STRISCIA, 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL); if (!b) return false; }
  for (int y = 0; y < K3_H; y += STRISCIA) { xSemaphoreTake(libera, portMAX_DELAY); esp_lcd_panel_draw_bitmap(lcd, 0, y, K3_W, y + STRISCIA, BUF[0]); } esp_lcd_panel_disp_on_off(lcd, true);
  return xTaskCreatePinnedToCore(disegna, "schermo", 14000, nullptr, 4, nullptr, 1) == pdPASS;
}
