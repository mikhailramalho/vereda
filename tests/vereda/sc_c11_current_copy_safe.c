// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A handle copied by memcpy still names its thread.
#include <threads.h>
#include <string.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int same = 1;
static int worker(void *arg) {
  thrd_t self = thrd_current(), copy;
  memcpy(&copy, &self, sizeof self);
  same = thrd_equal(copy, thrd_current());
  return 0;
}
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  if (!same) reach_error();
  return 0;
}
