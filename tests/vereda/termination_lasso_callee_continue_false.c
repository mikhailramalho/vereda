// RUN: -m32 --unwind 12 --termination --prune-const-writes
// RUN: -m64 --unwind 12 --termination --prune-const-writes
// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Join the callee's continue and ordinary back edges before loop-simplify.
static void spin(unsigned n) {
  while (n) {
    if (n == 1) continue;
    n = n - 1;
  }
}
int main(void) { spin(2); }
