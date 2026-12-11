// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// RUN: --property termination --incremental-bmc
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The simplest loop in a callee, with its integer argument fixed at the call.
static void spin(unsigned n) { while (n) {} }
int main(void) { spin(1); }
