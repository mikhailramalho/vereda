// RUN: --property termination --unwind 2
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Overflow remains undefined even when its result is dead after promotion.
int main(void) {
  int x = 2147483647;
  while (1) { x = x + 1; x = 2147483647; }
}
