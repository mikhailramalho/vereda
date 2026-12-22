// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// A disabled inner loop leaves the outer state unchanged. Other paths
// merge checked increments before re-entering the inner loop.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  int limit = __VERIFIER_nondet_int();
  int i = 0;
  while (i < n) {
    int j = 0;
    while (i < n && j < limit) {
      if (__VERIFIER_nondet_int()) {
        i += 2;
        j++;
      } else {
        i++;
        j += 2;
      }
    }
  }
}
