// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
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
