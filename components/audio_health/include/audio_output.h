#ifndef AUDIO_OUTPUT_H
#define AUDIO_OUTPUT_H
#include "driver/i2s_std.h"
/* A successful call must make progress. Never block the player indefinitely. */
esp_err_t audio_output_write(i2s_chan_handle_t channel, const void *data,
                             size_t size, size_t *written);
#endif
