// RUN: -m32 --unwind 12 --termination --prune-const-writes
// RUN: -m64 --unwind 12 --termination --prune-const-writes
// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The first activation returns; only the second activation spins.
static void spin(unsigned n) { while (n) {} }
int main(void) { spin(0); spin(1); }
