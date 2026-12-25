// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A number copied over a handle must not match the one Vereda gave the thread.
// The error is not reachable natively.
#include <threads.h>
#include <string.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int same;
static int worker(void *arg) {
  thrd_t self = thrd_current();
  unsigned long one = 1;
  memcpy(&self, &one, sizeof self);
  same = thrd_equal(self, thrd_current());
  return 0;
}
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  if (same) reach_error();
  return 0;
}
