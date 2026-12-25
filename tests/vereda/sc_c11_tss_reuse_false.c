// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A new key may get the number of a deleted one.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
int main(void) {
  tss_t a, b;
  if (tss_create(&a, 0) != thrd_success) return 0;
  tss_delete(a);
  if (tss_create(&b, 0) != thrd_success) return 0;
  if (a == b) reach_error();
  return 0;
}
