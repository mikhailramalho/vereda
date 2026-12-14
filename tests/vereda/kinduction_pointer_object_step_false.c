// RUN: --k-induction -m32 --max-k-step 5 --property unreach-call
// RUN: --k-induction -m64 --max-k-step 5 --property unreach-call
// EXPECT: Dropped loop invariant candidate @slot in pointer object set
// EXPECT: ^VERIFICATION FAILED$
// A callee installs a third address on a back edge. A missing points-to
// edge must not justify keeping the proposed object set.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int a, b, c;
int *slot = &a, *other;
static __attribute__((noinline)) void change(void) {
  volatile unsigned long bits = (unsigned long)&c;
  slot = (int *)bits;
}
int main(void) {
  int **p = __VERIFIER_nondet_uint() ? &slot : &other;
  *p = &b;
  unsigned i = 0;
  for (;;) {
    *slot = 1;
    if (slot == &c) reach_error();
    if (++i == 2) change();
  }
}
