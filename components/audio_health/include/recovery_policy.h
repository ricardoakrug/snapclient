#ifndef RECOVERY_POLICY_H
#define RECOVERY_POLICY_H
#include <stdbool.h>
#include <stdint.h>

typedef enum {
  RECOVERY_NONE,
  RECOVERY_PLAYER,
  RECOVERY_CONNECTION,
  RECOVERY_WIFI,
  RECOVERY_REBOOT
} recovery_action_t;

typedef struct {
  bool connected, muted, suspended;
  int64_t connected_ms, network_ms, input_ms, input_run_ms, output_ms;
} audio_progress_t;

typedef struct {
  unsigned stage;
  int64_t episode_ms, action_ms, output_at_action_ms;
} recovery_policy_t;

recovery_action_t recovery_evaluate(recovery_policy_t *policy,
                                    const audio_progress_t *progress,
                                    int64_t now_ms);
/* A receive timeout is transient; all other failures require a new socket. */
bool recovery_receive_reconnect(int error, int timeout_error);
#endif
