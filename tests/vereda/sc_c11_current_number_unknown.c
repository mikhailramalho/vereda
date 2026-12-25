// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// No handle is a small number, whatever number Vereda gives the thread.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
#ifdef VEREDA_NATIVE
static unsigned long __VERIFIER_nondet_ulong(void) { return rand() % 100; }
#else
extern unsigned long __VERIFIER_nondet_ulong(void);
#endif
static int bad;
static int worker(void *arg) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (n < 100 && thrd_current() == n) bad = 1;
  return 0;
}
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  if (bad) reach_error();
  return 0;
}
