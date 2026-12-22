// RUN: -m32 --unwind 12 --termination --prune-const-writes
// RUN: -m64 --unwind 12 --termination --prune-const-writes
// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Repeated calls from a caller loop must not share callee snapshots.
static void spin(unsigned n) { while (n) { n = n - 1; } }
int main(void) { unsigned n = 4; while (n) { spin(n); n = n - 1; } }
