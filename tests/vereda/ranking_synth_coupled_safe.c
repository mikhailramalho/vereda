// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// All three moves decrease 3x + 2y + z.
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
      z -= 4;
    }
  }
  return 0;
}
