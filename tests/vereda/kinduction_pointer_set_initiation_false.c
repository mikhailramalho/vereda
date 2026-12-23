// RUN: --k-induction -m32 --max-k-step 6 --property unreach-call
// RUN: --k-induction -m64 --max-k-step 6 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Dropped loop invariant candidate .* in pointer set
// The initial address is outside the proposed set and can survive the loop.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int a, b;
int main(void) {
  int other;
  int *p = &other;
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    if (++i == 5 && p != &a && p != &b) reach_error();
    if (__VERIFIER_nondet_uint()) p = &a;
    else if (__VERIFIER_nondet_uint()) p = &b;
  }
}
