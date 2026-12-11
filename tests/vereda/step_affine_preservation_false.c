// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A candidate equality (y == c) that breaks on a later iteration must be
// refuted by its preservation check without assuming its own postcondition.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned c = 0;
  unsigned y = 0;
  unsigned count = 0;

  while (__VERIFIER_nondet_uint()) {
    c = c + 1;
    y = y + 1;
    if (count == 4)
      y = y + 1;
    count = count + 1;
  }

  __VERIFIER_assert(y == c);
  return 0;
}
