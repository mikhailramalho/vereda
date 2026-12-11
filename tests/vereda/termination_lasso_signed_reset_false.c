// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: --property termination --incremental-bmc --k-induction
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The reset back edge defeats a strict-counter exclusion; no add overflows.
int main(void) {
  int x = 0;
  while (1) {
    if (x == 3) x = 0;
    else x = x + 1;
  }
}
