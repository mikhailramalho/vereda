// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Checking bound k = 2
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
volatile unsigned counter;
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  unsigned y = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x < 16 && y < 16);
  unsigned a = x, q = x * y;
  while (counter++ < 2) {
    __VERIFIER_assert(q == a * y);
    if (a == 0)
      break;
    ++a;
    q += y + 1;
  }
  __VERIFIER_assert(q == a * y);
}
