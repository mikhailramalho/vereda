// RUN: -m32 --unwind 12 --termination --prune-const-writes
// RUN: -m64 --unwind 12 --termination --prune-const-writes
// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Two suspended callers retain live integer values while a four-state global cycle spins.
static unsigned state;
static void spin(unsigned n) { while (n) { state = (state + 1) & 3; } }
static unsigned run(unsigned saved) { spin(1); return saved; }
int main(void) { return run(7); }
