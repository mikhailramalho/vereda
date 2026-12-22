// RUN: --unwind 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
int main(void) { volatile unsigned x = 2; while (x) { x = x - 1; } return 0; }
