// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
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
    if (i == 4) flag = 1;
    if (__VERIFIER_nondet_uint())
      __VERIFIER_assert(flag == 0);
    ++i;
  }
}
