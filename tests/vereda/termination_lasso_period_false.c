// RUN: --unwind 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
int main(void) { unsigned long x = 7; while (x) { if (x == 7) x = 1; else x ^= 3u; } return 0; }
