// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// RUN: --property termination --incremental-bmc
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Two suspended callers retain live integer values while a four-state global cycle spins.
static unsigned state;
static void spin(unsigned n) { while (n) { state = (state + 1) & 3; } }
static unsigned run(unsigned saved) { spin(1); return saved; }
int main(void) { return run(7); }
