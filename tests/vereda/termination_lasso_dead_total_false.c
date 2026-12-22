// RUN: --unwind 2 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Erasing a dead total operation preserves an actual infinite execution.
int main(void) {
  int x = 2147483647;
  while (1) { x = x ^ 1; x = 2147483647; }
}
