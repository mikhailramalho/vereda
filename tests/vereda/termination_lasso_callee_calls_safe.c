// RUN: -m32 --unwind 12 --termination --prune-const-writes
// RUN: -m64 --unwind 12 --termination --prune-const-writes
// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Only a returning helper changes the global loop state; omitting it makes a false cycle.
static unsigned fuel = 4;
static void step(void) { fuel = fuel - 1; }
static void spin(void) { while (fuel) { step(); } }
int main(void) { spin(); spin(); }
