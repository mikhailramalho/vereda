// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A live key keeps its number to itself, and a new key starts out null even if
// it got the number of a deleted one.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
int main(void) {
  static int x;
  tss_t a, b, c;
  if (tss_create(&a, 0) != thrd_success || tss_create(&b, 0) != thrd_success) return 0;
  if (tss_set(a, &x) != thrd_success || tss_set(b, &x) != thrd_success) return 0;
  tss_delete(a);
  if (tss_create(&c, 0) != thrd_success) return 0;
  if (b == c || tss_get(c) || tss_get(b) != &x) reach_error();
  return 0;
}
