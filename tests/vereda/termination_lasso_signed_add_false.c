// RUN: -m32 --unwind 4 --termination --prune-const-writes
// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The input add has nsw even though this execution never overflows.
int main(void) {
  int x = 0;
  while (1) { x = x + 1; x = 0; }
}
