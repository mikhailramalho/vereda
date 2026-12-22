// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
unsigned long counters[2] = {1, 2};
int main(void) { while (counters[0] || counters[1]) { counters[0] ^= 2UL; counters[1] ^= 1UL; } return 0; }
