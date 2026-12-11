// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// RUN: --property termination --incremental-bmc
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Join the callee's continue and ordinary back edges before loop-simplify.
static void spin(unsigned n) {
  while (n) {
    if (n == 1) continue;
    n = n - 1;
  }
}
int main(void) { spin(2); }
