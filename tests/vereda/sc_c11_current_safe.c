// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A thread knows itself from another.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static thrd_t first;
static int worker(void *arg) { return !thrd_equal(first, thrd_current()); }
int main(void) {
  thrd_t t;
  int other = 1;
  first = thrd_current();
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  int same = thrd_equal(t, thrd_current());
  thrd_join(t, &other);
  if (same || !other || !thrd_equal(first, thrd_current())) reach_error();
  return 0;
}
