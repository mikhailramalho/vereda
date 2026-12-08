// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The exit test bounds c to [0,100000] (a widening threshold, then
// narrowing), so c > 100000 never holds and st and a stay 0; the loop is
// far too long to unwind, and size, a global, keeps the walk from
// unrolling it in one go.
extern void __VERIFIER_assert(int);
int size = 100000;
int main(void) {
  int a = 0, c = 0, st = 0;
  while (c < size) {
    if (c > 100000)
      st = 1;
    if (c < size && st == 1)
      a = 1;
    c++;
  }
  __VERIFIER_assert(a == 0);
}
