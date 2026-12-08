// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @counter in \[0,
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
// A reachable reader keeps the counter in memory after global promotion.
int counter;
int read_counter(void) { return counter; }
int main(void) {
  __VERIFIER_assert(read_counter() == 0);
  while (counter < 1000) {
    if (__VERIFIER_nondet_uint())
      __VERIFIER_assert(counter >= 0);
    ++counter;
  }
  __VERIFIER_assert(counter == 1000);
}
