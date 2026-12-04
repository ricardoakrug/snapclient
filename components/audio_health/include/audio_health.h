#ifndef AUDIO_HEALTH_H
#define AUDIO_HEALTH_H
#include <stdbool.h>
#include <stddef.h>
#define AUDIO_FIRMWARE_VERSION "0.0.4-recovery3"
void audio_health_start(void);
void audio_health_suspend(void);
void audio_health_connected(bool connected);
void audio_health_poll(void);
void audio_health_packet(void);
void audio_health_input(void);
void audio_health_output(size_t bytes);
void audio_health_muted(bool muted);
void audio_health_resync(void);
void audio_health_request_player_reset(void);
void audio_health_request_resync(void);
bool audio_health_take_player_reset(bool *rebuild_i2s);
void audio_health_request_reconnect(void);
bool audio_health_take_reconnect(void);
size_t audio_health_json(char *buffer, size_t capacity);
#endif
