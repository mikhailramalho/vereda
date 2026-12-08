// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Loop invariant candidate
// Recursive calls conservatively suppress interval candidates.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int status;
// A store after the call keeps recursion from becoming a loop.
volatile unsigned depth;
void recurse(unsigned n) { if (n) { recurse(n - 1); depth = n; } else status = 1; }
int main(void) {
  recurse(1);
  for (unsigned i = 0; i < 2; ++i) {
    if (status < 2) ++status;
    __VERIFIER_assert(status < 3);
  }
  return 0;
}
