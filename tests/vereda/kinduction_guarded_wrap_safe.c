// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: Loop invariant candidate .* urem 3 in \[0,1\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// At the addition a wrap is possible. Only the following branch excludes
// it from the back edge, so the checked remainder proposal still matters.
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned old = x;
    x += 3u;
    if (x < old)
      return 0;
  }
  __VERIFIER_assert(x % 3u == 0);
  return 0;
}
