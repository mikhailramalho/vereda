// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT: type: loop_invariant
// EXPECT: value: .*cursor.*array.*4ULL
// EXPECT: value: .*cursor.*other
// EXPECT: value: .*cursor.*void \*\)0
// Definitions after run must retain the earlier declaration evidence.
// The exact set includes an interior address, a separate object and null.
// The slot lags the phi by one iteration and must be checked independently.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern int array[2], other;
int outside;
extern int *slot;
static void save(int *p) { slot = p; }
static int run(void) {
  int *cursor = array + 1;
  slot = __VERIFIER_nondet_uint() ? array + 1 : &other;
  while (__VERIFIER_nondet_uint()) {
    if (cursor != array + 1 && cursor != &other && cursor != 0)
      reach_error();
    if (slot != array + 1 && slot != &other && slot != 0)
      reach_error();
    save(cursor);
    cursor = __VERIFIER_nondet_uint() ? array + 1 :
             (__VERIFIER_nondet_uint() ? &other : 0);
  }
  return 0;
}

int array[2], other;
int *slot;
int main(void) { return run(); }
