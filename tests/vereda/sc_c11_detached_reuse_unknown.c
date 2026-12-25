// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A thread that detached itself frees its handle for the next one.
// NATIVE: UNDEFINED, the handle is used after its thread's lifetime
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int worker(void *arg) {
  thrd_detach(thrd_current());
  return 0;
}
static int other(void *arg) { return 0; }
int main(void) {
  thrd_t a, b;
  if (thrd_create(&a, worker, 0) != thrd_success) return 0;
  struct timespec pause = {0, 1000000};
  thrd_sleep(&pause, 0);
  if (thrd_create(&b, other, 0) != thrd_success) return 0;
  if (thrd_equal(a, b)) reach_error();
  thrd_join(b, 0);
  return 0;
}
