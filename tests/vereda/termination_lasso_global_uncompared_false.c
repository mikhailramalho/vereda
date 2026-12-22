// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
unsigned long counter = 1;
unsigned long *cursor = &counter;
int main(void) { while (*cursor) *cursor ^= 2UL; return 0; }
