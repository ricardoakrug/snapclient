#ifndef CONTROL_OUTPUT_H
#define CONTROL_OUTPUT_H
#include "lwip/api.h"
/* Timeout-enabled netconns require a bytes-written result, even for tiny
 * packets. */
err_t control_output_write(struct netconn *connection, const void *data,
                           size_t size);
#endif
