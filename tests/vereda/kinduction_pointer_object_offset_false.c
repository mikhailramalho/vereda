// RUN: --k-induction -m32 --max-k-step 5 --property unreach-call
// RUN: --k-induction -m64 --max-k-step 5 --property unreach-call
// EXPECT: @slot in pointer object set
// EXPECT-NOT: Dropped loop invariant candidate @slot
// EXPECT: ^VERIFICATION FAILED$
// Moving the pointer within one array preserves its object. Replacing it
// with the array base would miss the reach_error on the third iteration.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int a[2], b;
int *slot = a, *other;
int main(void) {
  int **p = __VERIFIER_nondet_uint() ? &slot : &other;
  *p = &b;
  unsigned i = 0;
  for (;;) {
    *slot = 1;
    if (slot == a + 1) reach_error();
    if (++i == 2) slot = a + 1;
  }
}
