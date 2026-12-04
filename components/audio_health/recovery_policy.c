#include "recovery_policy.h"
#include <string.h>

bool recovery_receive_reconnect(int error, int timeout_error) {
  return error != 0 && error != timeout_error;
}

recovery_action_t recovery_evaluate(recovery_policy_t *p,
                                    const audio_progress_t *s, int64_t now) {
  if (s->suspended || s->muted || s->output_ms > p->output_at_action_ms) {
    memset(p, 0, sizeof(*p));
    /* Fresh output may continue during a healthy stream. */
    p->output_at_action_ms = s->output_ms;
  }
  if (s->suspended || s->muted)
    return RECOVERY_NONE;
  bool network_stuck = s->connected && now - s->network_ms >= 20000;
  int64_t output_baseline =
      s->output_ms > s->input_run_ms ? s->output_ms : s->input_run_ms;
  bool player_stuck = s->input_ms > 0 && now - s->input_ms < 5000 &&
                      now - output_baseline >= 15000;
  if (!network_stuck && !player_stuck) {
    if (now - s->input_ms >= 15000)
      memset(p, 0, sizeof(*p));
    return RECOVERY_NONE;
  }
  if (!p->stage) {
    p->episode_ms = p->action_ms = now;
    p->output_at_action_ms = s->output_ms;
    p->stage = network_stuck ? 2 : 1;
    return network_stuck ? RECOVERY_CONNECTION : RECOVERY_PLAYER;
  }
  if (now - p->action_ms < 15000)
    return RECOVERY_NONE;
  recovery_action_t action = RECOVERY_NONE;
  if (p->stage == 1) {
    p->stage = 2;
    action = RECOVERY_CONNECTION;
  } else if (p->stage == 2) {
    p->stage = 3;
    action = RECOVERY_WIFI;
  } else if (p->stage == 3 && now - p->episode_ms >= 60000) {
    p->stage = 4;
    action = RECOVERY_REBOOT;
  }
  if (action != RECOVERY_NONE)
    p->action_ms = now;
  return action;
}
