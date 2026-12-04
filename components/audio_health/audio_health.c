#include "audio_health.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "recovery_policy.h"
#include <inttypes.h>
#include <stdio.h>

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static audio_progress_t progress;
static bool reset_player, rebuild_output, reconnect;
static uint32_t packets, chunks, resyncs, recoveries, output_errors;
static uint64_t output_bytes;
static recovery_action_t last_action;
static int64_t last_action_ms, resync_since_ms;
static const char *TAG = "RECOVERY";
#define BOOT_MAGIC 0x534E4152U
#define MAX_RECOVERY_BOOTS 3
static RTC_NOINIT_ATTR struct {
  uint32_t magic, boots;
  recovery_action_t reason;
} retained;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
void audio_health_connected(bool value) {
  int64_t now = now_ms();
  portENTER_CRITICAL(&mux);
  progress.connected = value;
  progress.network_ms = now;
  if (value)
    progress.connected_ms = now;
  progress.input_run_ms = 0;
  portEXIT_CRITICAL(&mux);
}
void audio_health_poll(void) {
  int64_t now = now_ms();
  portENTER_CRITICAL(&mux);
  progress.network_ms = now;
  portEXIT_CRITICAL(&mux);
}
void audio_health_packet(void) {
  portENTER_CRITICAL(&mux);
  packets++;
  portEXIT_CRITICAL(&mux);
}
void audio_health_input(void) {
  int64_t now = now_ms();
  portENTER_CRITICAL(&mux);
  if (!progress.input_run_ms || now - progress.input_ms >= 5000)
    progress.input_run_ms = now;
  progress.input_ms = now;
  chunks++;
  portEXIT_CRITICAL(&mux);
}
void audio_health_output(size_t bytes) {
  if (!bytes)
    return;
  int64_t now = now_ms();
  portENTER_CRITICAL(&mux);
  progress.output_ms = now;
  output_bytes += bytes;
  resync_since_ms = 0;
  portEXIT_CRITICAL(&mux);
}
void audio_health_muted(bool value) {
  portENTER_CRITICAL(&mux);
  progress.muted = value;
  portEXIT_CRITICAL(&mux);
}
void audio_health_resync(void) {
  int64_t now = now_ms();
  portENTER_CRITICAL(&mux);
  resyncs++;
  if (!resync_since_ms)
    resync_since_ms = now;
  portEXIT_CRITICAL(&mux);
}
void audio_health_request_player_reset(void) {
  portENTER_CRITICAL(&mux);
  reset_player = true;
  rebuild_output = true;
  output_errors++;
  portEXIT_CRITICAL(&mux);
}
void audio_health_request_resync(void) {
  portENTER_CRITICAL(&mux);
  reset_player = true;
  portEXIT_CRITICAL(&mux);
}
bool audio_health_take_player_reset(bool *rebuild_i2s) {
  portENTER_CRITICAL(&mux);
  bool value = reset_player;
  reset_player = false;
  *rebuild_i2s = rebuild_output;
  rebuild_output = false;
  portEXIT_CRITICAL(&mux);
  return value;
}
void audio_health_request_reconnect(void) {
  portENTER_CRITICAL(&mux);
  reconnect = true;
  portEXIT_CRITICAL(&mux);
}
bool audio_health_take_reconnect(void) {
  portENTER_CRITICAL(&mux);
  bool value = reconnect;
  reconnect = false;
  portEXIT_CRITICAL(&mux);
  return value;
}
void audio_health_suspend(void) {
  portENTER_CRITICAL(&mux);
  progress.suspended = true;
  portEXIT_CRITICAL(&mux);
}

static void configure_watchdog(void) {
  esp_task_wdt_config_t config = {
      .timeout_ms = 15000,
      .idle_core_mask = (1U << portNUM_PROCESSORS) - 1,
      .trigger_panic = retained.boots < MAX_RECOVERY_BOOTS};
  ESP_ERROR_CHECK(esp_task_wdt_reconfigure(&config));
}

static void supervisor(void *unused) {
  recovery_policy_t policy = {0};
  int64_t healthy_since = 0;
  ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
  for (;;) {
    ESP_ERROR_CHECK(esp_task_wdt_reset());
    int64_t now = now_ms();
    portENTER_CRITICAL(&mux);
    audio_progress_t snapshot = progress;
    portEXIT_CRITICAL(&mux);
    if (snapshot.output_ms > 0 && now - snapshot.output_ms < 5000 &&
        !snapshot.suspended) {
      if (!healthy_since)
        healthy_since = now;
      if (now - healthy_since >= 300000 && retained.boots) {
        bool rearm = retained.boots >= MAX_RECOVERY_BOOTS;
        retained.boots = 0;
        if (rearm)
          configure_watchdog();
      }
    } else
      healthy_since = 0;
    recovery_action_t action = recovery_evaluate(&policy, &snapshot, now);
    if (action != RECOVERY_NONE) {
      portENTER_CRITICAL(&mux);
      last_action = action;
      last_action_ms = now;
      recoveries++;
      if (action == RECOVERY_PLAYER) {
        reset_player = true;
        rebuild_output = true;
      }
      if (action == RECOVERY_CONNECTION || action == RECOVERY_WIFI)
        reconnect = true;
      portEXIT_CRITICAL(&mux);
      ESP_LOGW(TAG, "stage=%u input_age=%lld output_age=%lld reboot_budget=%lu",
               (unsigned)action, now - snapshot.input_ms,
               now - snapshot.output_ms,
               (unsigned long)(MAX_RECOVERY_BOOTS - retained.boots));
      if (action == RECOVERY_WIFI) {
        esp_wifi_disconnect();
        esp_wifi_connect();
      } else if (action == RECOVERY_REBOOT &&
                 retained.boots < MAX_RECOVERY_BOOTS) {
        retained.boots++;
        retained.reason = action;
        esp_restart();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void audio_health_start(void) {
  esp_reset_reason_t reason = esp_reset_reason();
  if (retained.magic != BOOT_MAGIC || reason == ESP_RST_POWERON) {
    retained.magic = BOOT_MAGIC;
    retained.boots = 0;
    retained.reason = RECOVERY_NONE;
  }
  if ((reason == ESP_RST_TASK_WDT || reason == ESP_RST_INT_WDT ||
       reason == ESP_RST_PANIC) &&
      retained.boots < MAX_RECOVERY_BOOTS)
    retained.boots++;
  configure_watchdog();
  progress.network_ms = now_ms();
  BaseType_t created =
      xTaskCreate(supervisor, "audio_health", 4096, NULL, 5, NULL);
  configASSERT(created == pdPASS);
}

static int64_t age(int64_t now, int64_t timestamp) {
  return timestamp ? now - timestamp : -1;
}
size_t audio_health_json(char *buffer, size_t capacity) {
  int64_t now = now_ms();
  wifi_ap_record_t ap = {0};
  bool wifi = esp_wifi_sta_get_ap_info(&ap) == ESP_OK;
  portENTER_CRITICAL(&mux);
  audio_progress_t s = progress;
  uint32_t np = packets, nc = chunks, nr = resyncs, na = recoveries,
           ne = output_errors;
  uint64_t nb = output_bytes;
  recovery_action_t action = last_action;
  int64_t action_ms = last_action_ms, resync_ms = resync_since_ms;
  portEXIT_CRITICAL(&mux);
  int n = snprintf(
      buffer, capacity,
      "{\"version\":\"%s\",\"uptime_ms\":%lld,\"connected\":%s,"
      "\"muted\":%s,\"suspended\":%s,\"rssi\":%d,\"wifi_connected\":%s,"
      "\"heap_free\":%lu,\"network_age_ms\":%lld,\"input_age_ms\":%lld,"
      "\"output_age_ms\":%lld,\"resync_age_ms\":%lld,\"packets\":%lu,"
      "\"chunks\":%lu,\"output_bytes\":%llu,\"resyncs\":%lu,"
      "\"recoveries\":%lu,\"output_errors\":%lu,\"last_recovery\":%u,"
      "\"recovery_age_ms\":%lld,"
      "\"recovery_boots\":%lu,\"boot_recovery\":%u,\"reset_reason\":%u}",
      AUDIO_FIRMWARE_VERSION, now, s.connected ? "true" : "false",
      s.muted ? "true" : "false", s.suspended ? "true" : "false",
      wifi ? ap.rssi : 0, wifi ? "true" : "false",
      (unsigned long)esp_get_free_heap_size(), age(now, s.network_ms),
      age(now, s.input_ms), age(now, s.output_ms), age(now, resync_ms),
      (unsigned long)np, (unsigned long)nc, (unsigned long long)nb,
      (unsigned long)nr, (unsigned long)na, (unsigned long)ne, (unsigned)action,
      age(now, action_ms), (unsigned long)retained.boots,
      (unsigned)retained.reason, (unsigned)esp_reset_reason());
  return n > 0 && (size_t)n < capacity ? (size_t)n : 0;
}
