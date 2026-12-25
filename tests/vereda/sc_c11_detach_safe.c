// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A thread may detach itself.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int worker(void *arg) { return thrd_detach(thrd_current()); }
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_sleep(&(struct timespec){0, 1000000}, 0);
  return 0;
}
