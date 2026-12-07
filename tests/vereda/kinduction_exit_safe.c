// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned x = 0;
  while (x < 100) {
    x += __VERIFIER_nondet_uint() & 1;
  }
  __VERIFIER_assert(x == 100);
}
