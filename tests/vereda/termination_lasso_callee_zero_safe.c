// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// RUN: --property termination --incremental-bmc
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// An unreachable callee back edge cannot establish non-termination.
static void spin(unsigned n) { while (n) {} }
int main(void) { spin(0); }
