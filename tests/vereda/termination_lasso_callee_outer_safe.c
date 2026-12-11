// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// RUN: --property termination --incremental-bmc
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Repeated calls from a caller loop must not share callee snapshots.
static void spin(unsigned n) { while (n) { n = n - 1; } }
int main(void) { unsigned n = 4; while (n) { spin(n); n = n - 1; } }
