// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// RUN: --property termination --incremental-bmc
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Separate finite activations revisit local states but advance a shared global.
static unsigned ticks;
static void step(unsigned limit) {
  unsigned state = 0;
  while (ticks != limit) { state = (state + 1) & 1; ticks = ticks + 1; }
}
int main(void) { step(4); step(8); }
