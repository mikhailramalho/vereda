// RUN: --unwind 2 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Overflow remains undefined even when its result is dead after promotion.
int main(void) {
  int x = 2147483647;
  while (1) { x = x + 1; x = 2147483647; }
}
