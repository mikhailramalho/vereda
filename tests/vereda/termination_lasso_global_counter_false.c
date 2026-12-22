// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
unsigned long counter = 1;
int main(void) { while (counter) counter ^= 2UL; return 0; }
