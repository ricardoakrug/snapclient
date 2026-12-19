#pragma once
#include <stdbool.h>

/* True when the Authorization header is "Bearer <token>" and the token is not empty.
 * The compare time does not depend on where the first different byte is. */
bool reboot_authorized(const char *header, const char *token);
