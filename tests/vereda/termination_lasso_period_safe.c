// RUN: --unwind 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
int main(void) { unsigned long x = 1; while (x) { x ^= 1u; } return 0; }
