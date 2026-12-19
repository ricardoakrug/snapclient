#include "reboot_auth.h"
#include <string.h>

bool reboot_authorized(const char *header, const char *token) {
  static const char prefix[] = "Bearer ";
  if (!header || !token || !token[0])
    return false;
  if (strncmp(header, prefix, sizeof(prefix) - 1))
    return false;
  const char *given = header + sizeof(prefix) - 1;
  size_t given_length = strlen(given), token_length = strlen(token);
  unsigned char difference = given_length != token_length;
  for (size_t i = 0; i < token_length; i++)
    difference |= (unsigned char)(token[i] ^ given[i < given_length ? i : 0]);
  return !difference;
}
