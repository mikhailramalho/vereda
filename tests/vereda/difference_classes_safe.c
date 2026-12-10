// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Counters that add the same constant on every path are tied to the first
// one only; the relations between the others must follow from those.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned s = __VERIFIER_nondet_uint();
  unsigned a = 0, b = s, c = 3, d = s + 7;
  while (__VERIFIER_nondet_uint()) {
    if (__VERIFIER_nondet_uint()) {
      a += 2;
      b += 2;
    } else {
      b += 2;
      a += 2;
    }
    c += 2;
    d += 2;
  }
  __VERIFIER_assert(c - b == 3 - s && d - c == s + 4 && d - b == 7);
}
