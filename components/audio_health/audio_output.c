#include "audio_output.h"
#include "audio_health.h"

esp_err_t audio_output_write(i2s_chan_handle_t channel, const void *data,
                             size_t size, size_t *written) {
  *written = 0;
  esp_err_t result = i2s_channel_write(channel, data, size, written, 250);
  if (*written)
    audio_health_output(*written);
  if (result != ESP_OK || !*written) {
    audio_health_request_player_reset();
    return result == ESP_OK ? ESP_ERR_TIMEOUT : result;
  }
  return ESP_OK;
}
