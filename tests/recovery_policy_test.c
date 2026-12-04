#include "recovery_policy.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  recovery_policy_t policy = {0};
  audio_progress_t p = {.connected = true,
                        .connected_ms = 1000,
                        .network_ms = 20000,
                        .input_ms = 20000,
                        .input_run_ms = 1000};
  assert(recovery_evaluate(&policy, &p, 20000) == RECOVERY_PLAYER);
  p.input_ms = p.network_ms = 35000;
  assert(recovery_evaluate(&policy, &p, 35000) == RECOVERY_CONNECTION);
  p.input_ms = p.network_ms = 50000;
  assert(recovery_evaluate(&policy, &p, 50000) == RECOVERY_WIFI);
  p.input_ms = p.network_ms = 65000;
  assert(recovery_evaluate(&policy, &p, 65000) == RECOVERY_NONE);
  p.input_ms = p.network_ms = 80000;
  assert(recovery_evaluate(&policy, &p, 80000) == RECOVERY_REBOOT);
  assert(recovery_evaluate(&policy, &p, 95000) == RECOVERY_NONE);
  p.output_ms = 95000;
  assert(recovery_evaluate(&policy, &p, 95000) == RECOVERY_NONE);
  assert(policy.stage == 0);

  /* Pausing after a fault must cancel escalation, even without output. */
  policy =
      (recovery_policy_t){.stage = 2, .episode_ms = 20000, .action_ms = 35000};
  p = (audio_progress_t){
      .connected = true, .network_ms = 90000, .input_ms = 35000};
  assert(recovery_evaluate(&policy, &p, 90000) == RECOVERY_NONE);
  assert(policy.stage == 0);
  /* Starting after a long pause gives the player a full grace period. */
  p.input_ms = p.input_run_ms = p.network_ms = 100000;
  assert(recovery_evaluate(&policy, &p, 100000) == RECOVERY_NONE);
  p.input_ms = p.network_ms = 114000;
  assert(recovery_evaluate(&policy, &p, 114000) == RECOVERY_NONE);

  for (int i = 0; i < 3; i++) {
    policy = (recovery_policy_t){0};
    p = (audio_progress_t){.connected = true,
                           .connected_ms = 1000,
                           .network_ms = 20000,
                           .input_ms = 20000,
                           .input_run_ms = 1000};
    if (i == 0)
      p.muted = true;
    if (i == 1)
      p.suspended = true;
    if (i == 2)
      p.output_ms = 19500; /* Includes digital silence written to I2S. */
    assert(recovery_evaluate(&policy, &p, 20000) == RECOVERY_NONE);
  }
  /* Offline server and healthy polling are not grounds for a reboot. */
  policy = (recovery_policy_t){0};
  p = (audio_progress_t){.network_ms = 500000};
  assert(recovery_evaluate(&policy, &p, 500000) == RECOVERY_NONE);
  p.connected = true;
  p.connected_ms = 1000;
  p.network_ms = 1000;
  assert(recovery_evaluate(&policy, &p, 500000) == RECOVERY_CONNECTION);
  assert(!recovery_receive_reconnect(0, -3));
  assert(!recovery_receive_reconnect(-3, -3));
  assert(recovery_receive_reconnect(-11, -3)); /* ERR_CONN */
  assert(recovery_receive_reconnect(-14, -3)); /* ERR_RST */
  assert(recovery_receive_reconnect(-15, -3)); /* ERR_CLSD */
  puts("PASS: staged recovery, pause/mute/OTA, offline, resumed input, "
       "socket errors");
}
