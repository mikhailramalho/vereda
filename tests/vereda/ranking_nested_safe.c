// RUN: -m32 --property termination --max-k-step 5
// RUN: -m64 --property termination --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern int __VERIFIER_nondet_int(void);
// Include both the break and the exit after three backedges.
int main(void) {
  unsigned x = 500;
  while (x > 1) {
    unsigned i = 0;
    while (i < 3) {
      if (__VERIFIER_nondet_int()) break;
      ++i;
    }
    x -= i == 3 ? 1 : 2;
  }
  return 0;
}
