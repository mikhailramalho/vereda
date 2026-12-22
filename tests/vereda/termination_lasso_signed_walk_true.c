// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: --incremental-bmc --k-induction --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Only the original walk may supply TRUE after the checked search fails.
static int fuel = 5;
static void step(void) { fuel = fuel - 1; }
int main(void) {
  while (fuel > 0) step();
  return 0;
}
