// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// aio_read runs the function its sigevent names in a new thread (#2701).
#include <aio.h>
#include <unistd.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static char buf[4];
static void done(union sigval v) { reach_error(); }
int main(void) {
  static struct aiocb cb;
  cb.aio_buf = buf;
  cb.aio_nbytes = 4;
  cb.aio_sigevent.sigev_notify = SIGEV_THREAD;
  cb.aio_sigevent.sigev_notify_function = done;
  if (aio_read(&cb) == 0)
    sleep(1);
  return 0;
}
