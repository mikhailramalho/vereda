// RUN: -m32 --unwind 12 --termination --prune-const-writes
// RUN: -m64 --unwind 12 --termination --prune-const-writes
// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The simplest loop in a callee, with its integer argument fixed at the call.
static void spin(unsigned n) { while (n) {} }
int main(void) { spin(1); }
