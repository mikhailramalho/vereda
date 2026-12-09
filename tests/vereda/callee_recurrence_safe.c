// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: Loop invariant candidate .* in \[0,1\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// i = {0,+,1} and j = {seed,+,2}, so j - 2*i - seed stays 0.
// main changes the global before the call; its initializer is not the seed.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
static unsigned initial = 5;
static void run(unsigned seed) {
  unsigned i = 0, j = seed;
  while (__VERIFIER_nondet_uint()) {
    i++;
    j += 2;
  }
  if (j != 2 * i + seed)
    __VERIFIER_error();
}

static void caller(void) { run(initial); }
int main(void) { initial = 11; caller(); }
