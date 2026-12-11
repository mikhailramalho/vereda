// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// RUN: --property termination --incremental-bmc
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The first activation returns; only the second activation spins.
static void spin(unsigned n) { while (n) {} }
int main(void) { spin(0); spin(1); }
