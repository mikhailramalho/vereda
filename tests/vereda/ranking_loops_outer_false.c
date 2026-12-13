// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// An early child exit can be followed by a zero decrement.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned long x = 10000;
  while (x > 1) {
    for (unsigned inner = 0; inner < 3; ++inner) {
      if (__VERIFIER_nondet_int()) break;
    }
    x -= __VERIFIER_nondet_int() ? 0 : 2;
  }
  return 0;
}
