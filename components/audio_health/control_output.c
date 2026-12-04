#include "control_output.h"
#include "lwip/err.h"

err_t control_output_write(struct netconn *connection, const void *data,
                           size_t size) {
  if (!connection)
    return ERR_CONN;
  size_t written = 0;
  /* COPY is required because the caller releases the packet before its TCP
   * ACK. */
  err_t error =
      netconn_write_partly(connection, data, size, NETCONN_COPY, &written);
  if (error != ERR_OK)
    return error;
  return written == size ? ERR_OK : ERR_TIMEOUT;
}
