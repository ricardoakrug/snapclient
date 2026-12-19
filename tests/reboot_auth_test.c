#include "reboot_auth.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  assert(reboot_authorized("Bearer s3cret", "s3cret"));
  assert(!reboot_authorized("Bearer s3cre", "s3cret"));
  assert(!reboot_authorized("Bearer s3cret!", "s3cret"));
  assert(!reboot_authorized("Bearer S3cret", "s3cret"));
  assert(!reboot_authorized("bearer s3cret", "s3cret"));
  assert(!reboot_authorized("s3cret", "s3cret"));
  assert(!reboot_authorized("Bearer ", "s3cret"));
  assert(!reboot_authorized("", "s3cret"));
  assert(!reboot_authorized(NULL, "s3cret"));
  /* An empty token disables the route, even for an empty bearer. */
  assert(!reboot_authorized("Bearer ", ""));
  assert(!reboot_authorized("Bearer x", NULL));
  puts("PASS: reboot bearer token match, prefix, length and empty token");
}
