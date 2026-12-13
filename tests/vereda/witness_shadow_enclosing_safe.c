// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @g urem 2 in \[0,1\)
// EXPECT: Proved by k-induction
// EXPECT: content: \[\]
// EXPECT-NOT: loop_invariant
// The unused local still hides the global at the loop keyword.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned g = 0;
static void inc(void) { g += 2; }
int main(void) {
  unsigned *p = &g;
  {
    unsigned g;
    while (__VERIFIER_nondet_uint()) {
      inc();
      if (__VERIFIER_nondet_uint() && *p % 2)
        reach_error();
    }
  }
}
