// RUN: -m32 --k-induction --max-k-step 5 --explicit-state-search=false
// RUN: -m64 --k-induction --max-k-step 5 --explicit-state-search=false
// EXPECT: Loop invariant candidate %\S+ in \[0,1\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Dropped
// s stays 0, which the interval [0,1) proves without unrolling.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
static void run(void) {
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    if (s != 0)
      ++s;
    if (__VERIFIER_nondet_uint())
      if (s != 0)
        __VERIFIER_error();
  }
}

static void caller(void) { run(); }
int main(void) { caller(); }
