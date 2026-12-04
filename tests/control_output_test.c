#include "control_output.h"
#include "lwip/err.h"
#include <assert.h>
#include <stdio.h>
static int result;
static size_t accepted;
err_t netconn_write_partly(struct netconn *conn, const void *data, size_t size,
                           unsigned char flags, size_t *written) {
  (void)data;
  (void)size;
  /* This is the lwIP contract that rejected the first device handshake. */
  if (conn->send_timeout && !written)
    return ERR_VAL;
  assert(flags == NETCONN_COPY);
  *written = accepted;
  return result;
}
int main(void) {
  struct netconn conn = {.send_timeout = 2000};
  accepted = 24;
  assert(control_output_write(&conn, "hello", 24) == ERR_OK);
  accepted = 12;
  assert(control_output_write(&conn, "hello", 24) == ERR_TIMEOUT);
  result = ERR_CONN;
  assert(control_output_write(&conn, "hello", 24) == ERR_CONN);
  assert(control_output_write(NULL, "hello", 24) == ERR_CONN);
  puts("PASS: timeout-enabled control sends, partial writes, buffer copying "
       "and closed sockets");
}
