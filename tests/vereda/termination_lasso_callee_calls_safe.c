// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// RUN: --property termination --incremental-bmc
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Only a returning helper changes the global loop state; omitting it makes a false cycle.
static unsigned fuel = 4;
static void step(void) { fuel = fuel - 1; }
static void spin(void) { while (fuel) { step(); } }
int main(void) { spin(); spin(); }
