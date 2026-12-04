#ifndef TEST_I2S_STD_H
#define TEST_I2S_STD_H
#include <stddef.h>
#include <stdint.h>
typedef void *i2s_chan_handle_t;
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERR_TIMEOUT 0x107
int i2s_channel_write(i2s_chan_handle_t, const void *, size_t, size_t *,
                      uint32_t);
#endif
