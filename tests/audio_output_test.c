#include "audio_output.h"
#include <assert.h>
#include <stdio.h>
static unsigned resets, output;
static size_t driver_written;
static int driver_result;
int i2s_channel_write(i2s_chan_handle_t channel, const void *data, size_t size,
                      size_t *written, uint32_t timeout) {
  (void)channel;
  (void)data;
  (void)size;
  assert(timeout == 250);
  *written = driver_written;
  return driver_result;
}
void audio_health_output(size_t bytes) { output += bytes; }
void audio_health_request_player_reset(void) { resets++; }
int main(void) {
  size_t written;
  driver_written = 100;
  assert(audio_output_write(NULL, NULL, 100, &written) == ESP_OK);
  assert(output == 100 && resets == 0 && written == 100);
  driver_written = 0; /* Even ESP_OK with no bytes must not spin forever. */
  assert(audio_output_write(NULL, NULL, 100, &written) == ESP_ERR_TIMEOUT);
  assert(output == 100 && resets == 1);
  driver_result = ESP_ERR_TIMEOUT;
  assert(audio_output_write(NULL, NULL, 100, &written) == ESP_ERR_TIMEOUT);
  assert(output == 100 && resets == 2);
  driver_written = 20; /* Partial writes count only the actual output bytes. */
  assert(audio_output_write(NULL, NULL, 100, &written) == ESP_ERR_TIMEOUT);
  assert(output == 120 && resets == 3);
  puts("PASS: real audio write path bounds blocking and detects "
       "zero/error/partial writes");
}
