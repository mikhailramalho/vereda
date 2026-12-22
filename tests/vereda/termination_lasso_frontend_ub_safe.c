// RUN: --unwind 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
int main(void) { (void)(1 / 1); while (0) {} return 0; }
