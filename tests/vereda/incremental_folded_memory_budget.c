// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 32 --folded-term-budget 16 --no-summarize-array-loops
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 32 --folded-term-budget 16 --no-summarize-array-loops -DUPDATE=1
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 32 --folded-term-budget 16 --no-summarize-array-loops -DUPDATE=2
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: VERIFICATION FAILED
// This test exercises the growth cap itself. The concrete counter folds,
// but the callee grows a symbolic scalar in memory outside the header phis.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
#ifndef UPDATE
#define UPDATE 0
#endif
#if UPDATE
#include <stdatomic.h>
static _Atomic unsigned state;
#else
static unsigned state;
#endif
__attribute__((noinline)) static void advance(void) {
#if UPDATE == 1
  unsigned old = atomic_load(&state);
  atomic_fetch_add(&state, old * old + 2u - old);
#elif UPDATE == 2
  unsigned old = atomic_load(&state);
  atomic_compare_exchange_strong(&state, &old, old * old + 2u);
#else
  state = state * state + 2u;
#endif
}
int main(void) {
  state = __VERIFIER_nondet_uint() & ~1u;
  for (unsigned i = 0; i < 2000; ++i)
    advance();
  if (state & 1u)
    reach_error();
  return 0;
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
unsigned __VERIFIER_nondet_uint(void) { return 4u; }
void reach_error(void) { abort(); }
#endif
