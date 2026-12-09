// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A checked return from the last loop must reach the caller's assertion.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned first(void) {
  unsigned i = 0;
  while (i < 3)
    i += __VERIFIER_nondet_uint() & 1;
  return i;
}
static unsigned second(unsigned a) {
  unsigned j = a;
  while (j < 5)
    j += __VERIFIER_nondet_uint() & 1;
  return j;
}
int main(void) {
  unsigned a = first();
  unsigned b = second(a);
  __VERIFIER_assert(b != 5);
}
