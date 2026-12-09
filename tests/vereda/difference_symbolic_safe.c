// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Conditional updates preserve the header differences, including wraparound.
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

    } else {
      --y;
      --z;
    }
    ++count;
  }
  __VERIFIER_assert(w - x == a - b && y == z);
}
