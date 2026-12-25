// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// These calls ask for no thread, and for no signal with a handler.
#define _GNU_SOURCE
#include <aio.h>
#include <netdb.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static char buf[4];
int main(void) {
  static struct aiocb none, zero, both[2];
  struct aiocb *list[] = {&both[0], 0, &both[1]};
  none.aio_buf = zero.aio_buf = both[0].aio_buf = both[1].aio_buf = buf;
  none.aio_sigevent.sigev_notify = SIGEV_NONE;
  both[0].aio_sigevent.sigev_notify = SIGEV_NONE;
  aio_read(&none);
  aio_write(&zero);
  lio_listio(LIO_NOWAIT, list, 3, 0);
  static struct gaicb request;
  struct gaicb *requests[] = {&request};
  getaddrinfo_a(GAI_NOWAIT, requests, 1, 0);
  return 0;
}
