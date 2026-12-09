// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate
// Recursive summaries converge for mutual recursion.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int status;
volatile unsigned depth;
void second(unsigned);
void first(unsigned n) { if (n) { second(n - 1); depth = n; } else status = 1; }
void second(unsigned n) { if (n) { first(n - 1); depth = n; } else status = 1; }
int main(void) {
  first(3);
  for (unsigned i = 0; i < 2; ++i) {
    if (status < 2) ++status;
    __VERIFIER_assert(status < 3);
  }
  return 0;
}
