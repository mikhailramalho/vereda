// RUN: --property termination --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Erasing a dead total operation preserves an actual infinite execution.
int main(void) {
  int x = 2147483647;
  while (1) { x = x ^ 1; x = 2147483647; }
}
