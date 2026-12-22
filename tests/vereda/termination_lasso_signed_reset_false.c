// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: --incremental-bmc --k-induction --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The reset back edge defeats a strict-counter exclusion; no add overflows.
int main(void) {
  int x = 0;
  while (1) {
    if (x == 3) x = 0;
    else x = x + 1;
  }
}
