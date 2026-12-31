// Altoparlante (ES8311) e microfoni (ES7210) sullo stesso I2S a 24 kHz.
#include "scheda.h"
#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>
enum { BLOCCO = FREQ / 100 }; volatile float livelloMic = 0; static esp_codec_dev_handle_t cassa, mic;
static void voce(void *) {
  static int16_t m[BLOCCO], s[BLOCCO * 2]; for (;;) { { Presa p; k3_audio(m, BLOCCO, FREQ); } for (int i = 0; i < BLOCCO; i++) s[i * 2] = s[i * 2 + 1] = m[i]; if (esp_codec_dev_write(cassa, s, sizeof s) != ESP_CODEC_DEV_OK) vTaskDelay(pdMS_TO_TICKS(10)); } }
static void orecchie(void *) {
  static int16_t s[BLOCCO * 2], m[BLOCCO]; float dc = 0, liv = 0; int zitto = 0;
  for (;;) {
    if (esp_codec_dev_read(mic, s, sizeof s) != ESP_CODEC_DEV_OK) { vTaskDelay(pdMS_TO_TICKS(10)); continue; } float e = 0;
    for (int i = 0; i < BLOCCO; i++) { float v = (s[i * 2] + s[i * 2 + 1]) * .5f; dc += (v - dc) * .002f; v -= dc; e += v * v; m[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
    e = sqrtf(e / BLOCCO) / 32768; if (k3_parla()) zitto = 35; else if (zitto) zitto--; // non deve sentire se stesso, né la sua coda nella stanza
    liv += ((zitto ? 0 : e) - liv) * .5f; livelloMic = liv; if (!zitto) micBlocco(m, BLOCCO); else micBlocco(nullptr, 0);
  }
}
bool audioInizia(void) {
  i2s_chan_handle_t tx, rx; i2s_chan_config_t c = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER); c.dma_desc_num = 6; c.dma_frame_num = BLOCCO; c.auto_clear = true; if (i2s_new_channel(&c, &tx, &rx) != ESP_OK) return false;
  i2s_std_config_t s = {}; s.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(FREQ); s.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  s.gpio_cfg.mclk = (gpio_num_t)P_MCLK; s.gpio_cfg.bclk = (gpio_num_t)P_BCLK; s.gpio_cfg.ws = (gpio_num_t)P_LRCK; s.gpio_cfg.dout = (gpio_num_t)P_VOCE; s.gpio_cfg.din = (gpio_num_t)P_MIC;
  if (i2s_channel_init_std_mode(tx, &s) != ESP_OK || i2s_channel_init_std_mode(rx, &s) != ESP_OK) return false; i2s_channel_enable(tx); i2s_channel_enable(rx);
  audio_codec_i2s_cfg_t di = {}; di.port = 0; di.rx_handle = rx; di.tx_handle = tx; const audio_codec_data_if_t *dati = audio_codec_new_i2s_data(&di); const audio_codec_gpio_if_t *gpio = audio_codec_new_gpio();
  audio_codec_i2c_cfg_t i = {}; i.port = 0; i.bus_handle = busI2C; esp_codec_dev_sample_info_t fs = {}; fs.bits_per_sample = 16; fs.channel = 2; fs.sample_rate = FREQ; bool ok = true;
  i.addr = ES8311_CODEC_DEFAULT_ADDR; es8311_codec_cfg_t e = {}; e.ctrl_if = audio_codec_new_i2c_ctrl(&i); e.gpio_if = gpio; e.codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC; e.pa_pin = -1; e.use_mclk = true;
  esp_codec_dev_cfg_t d = {}; d.dev_type = ESP_CODEC_DEV_TYPE_OUT; d.codec_if = es8311_codec_new(&e); d.data_if = dati; if (d.codec_if) cassa = esp_codec_dev_new(&d);
  if (cassa && esp_codec_dev_open(cassa, &fs) == ESP_CODEC_DEV_OK) { esp_codec_dev_set_out_vol(cassa, 70); espansore(EX_AMPLI, true); xTaskCreatePinnedToCore(voce, "voce", 6000, nullptr, 16, nullptr, 0); } else ok = false;
  i.addr = ES7210_CODEC_DEFAULT_ADDR; es7210_codec_cfg_t r = {}; r.ctrl_if = audio_codec_new_i2c_ctrl(&i); r.mic_selected = ES7210_SEL_MIC1 | ES7210_SEL_MIC2;
  esp_codec_dev_cfg_t q = {}; q.dev_type = ESP_CODEC_DEV_TYPE_IN; q.codec_if = es7210_codec_new(&r); q.data_if = dati; if (q.codec_if) mic = esp_codec_dev_new(&q);
  if (mic && esp_codec_dev_open(mic, &fs) == ESP_CODEC_DEV_OK) { esp_codec_dev_set_in_gain(mic, 30); xTaskCreatePinnedToCore(orecchie, "orecchie", 6000, nullptr, 15, nullptr, 0); } else ok = false;
  return ok;
}
