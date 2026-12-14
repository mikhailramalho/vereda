// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
// The three moves form a cycle when the final move costs one.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned x = 30, y = 30, z = 30;
  while (x && y && z >= 4 && x < 80 && y < 80 && z < 80) {
    if (__VERIFIER_nondet_int()) {
      --x;
      ++y;
    } else if (__VERIFIER_nondet_int()) {
      --y;
      ++z;
    } else {
      ++x;
      z -= 1;
    }
  }
  return 0;
}
