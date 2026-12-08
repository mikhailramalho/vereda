// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: Loop invariant candidate %\S+ in \[0,1\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Dropped
// s stays 0, which no bound shows: only the interval [0,1) proves it.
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
