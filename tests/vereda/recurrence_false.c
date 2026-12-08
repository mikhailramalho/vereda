// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As recurrence_safe.c, but the assertion fails once i reaches 6.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 0, j = 5;
  while (__VERIFIER_nondet_uint()) {
    i++;
    j += 2;
  }
  __VERIFIER_assert(j != 2 * i + 5 || i < 6);
}
