// RUN: -m32 --property termination --unwind 4
// RUN: -m64 --property termination --unwind 4
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The input add has nsw even though this execution never overflows.
int main(void) {
  int x = 0;
  while (1) { x = x + 1; x = 0; }
}
