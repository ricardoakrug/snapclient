#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
TEST_DIR=$(mktemp -d)
trap 'rm -rf "$TEST_DIR"' EXIT HUP INT TERM
cc -std=c11 -Wall -Wextra -Werror -I components/audio_health/include \
  tests/recovery_policy_test.c components/audio_health/recovery_policy.c \
  -o "$TEST_DIR/policy"
"$TEST_DIR/policy"
cc -std=c11 -Wall -Wextra -Werror -Wno-unused-parameter \
  -I tests/stubs -I components/audio_health/include tests/audio_output_test.c \
  components/audio_health/audio_output.c -o "$TEST_DIR/output"
"$TEST_DIR/output"
cc -std=c11 -Wall -Wextra -Werror -I tests/stubs -I components/audio_health/include \
  tests/control_output_test.c components/audio_health/control_output.c \
  -o "$TEST_DIR/control"
"$TEST_DIR/control"
cc -std=c11 -Wall -Wextra -Werror -I components/ui_http_server \
  tests/reboot_auth_test.c components/ui_http_server/reboot_auth.c \
  -o "$TEST_DIR/reboot"
"$TEST_DIR/reboot"
