// RUN: -m32 --unwind 12 --termination --prune-const-writes
// RUN: -m64 --unwind 12 --termination --prune-const-writes
// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Separate finite activations revisit local states but advance a shared global.
static unsigned ticks;
static void step(unsigned limit) {
  unsigned state = 0;
  while (ticks != limit) { state = (state + 1) & 1; ticks = ticks + 1; }
}
int main(void) { step(4); step(8); }
