// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate
// Recursive summaries converge for loop recursion.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int status;
unsigned visits;
volatile unsigned depth;
void recurse(unsigned n) { for (unsigned j = 0; j < n; ++j) { recurse(n - 1); depth = j; } status = 1; ++visits; }
int main(void) {
  recurse(2);
  for (unsigned i = 0; i < 2; ++i) {
    if (status < 2) ++status;
    __VERIFIER_assert(status < 3);
  }
  return 0;
}
