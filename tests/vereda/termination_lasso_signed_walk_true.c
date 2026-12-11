// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: --property termination --incremental-bmc --k-induction
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Only the original walk may supply TRUE after the checked search fails.
static int fuel = 5;
static void step(void) { fuel = fuel - 1; }
int main(void) {
  while (fuel > 0) step();
  return 0;
}
