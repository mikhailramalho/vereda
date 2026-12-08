// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// One branch breaks the relation on the seventh iteration; induction must
// still expose the violation after preserving the relation for six iterations.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned a = __VERIFIER_nondet_uint();
  unsigned b = __VERIFIER_nondet_uint();
  unsigned w = a, x = b;
  unsigned y = b, z = y;
  unsigned count = 0;
  while (__VERIFIER_nondet_uint()) {
    if (__VERIFIER_nondet_uint()) {
      ++w;
      ++x;
      if (count == 6) ++w;
    } else {
      --y;
      --z;
    }
    ++count;
  }
  __VERIFIER_assert(w - x == a - b && y == z);
}
