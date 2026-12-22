// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
unsigned long counters[2] = {1, 2};
int main(void) { while (counters[0] || counters[1]) { counters[0] ^= 1UL; counters[1] ^= 2UL; } return 0; }
