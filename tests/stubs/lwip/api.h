#include <stddef.h>
typedef int err_t;
struct netconn {
  int send_timeout;
};
#define NETCONN_COPY 1
err_t netconn_write_partly(struct netconn *, const void *, size_t,
                           unsigned char, size_t *);
