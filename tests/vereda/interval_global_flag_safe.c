// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @flag in \[0,
extern void __VERIFIER_assert(int);
// A reachable reader keeps the flag in memory; its initializer seeds the range.
extern unsigned __VERIFIER_nondet_uint(void);
unsigned flag;
unsigned read_flag(void) { return flag; }
int main(void) {
  __VERIFIER_assert(read_flag() == 0);
  unsigned i = 0;
  while (i < 1000) {
    if (flag != 0) ++flag;
    if (__VERIFIER_nondet_uint())
      __VERIFIER_assert(flag == 0);
    ++i;
  }
}
