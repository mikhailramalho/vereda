// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Keys, sleep and thread identity in a program with one thread.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
int main(void) {
  tss_t a, b;
  int x = 1, y = 2;
  struct timespec none = {0, 1}, bad = {0, -1};
  if (tss_create(&a, 0) != thrd_success || tss_create(&b, 0) != thrd_success) return 0;
  if (tss_get(a)) reach_error();
  tss_set(a, &x);
  tss_set(b, &y);
  thrd_yield();
  int slept = thrd_sleep(&none, 0);
  int ok = *(int *)tss_get(a) == 1 && *(int *)tss_get(b) == 2 && a != b &&
           thrd_equal(thrd_current(), thrd_current()) &&
           (slept == 0 || slept == -1) && thrd_sleep(&bad, 0) < -1;
  if (!ok) reach_error();
  return 0;
}
