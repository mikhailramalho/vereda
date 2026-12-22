// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern unsigned long __VERIFIER_nondet_ulong(void);
unsigned long counter;
int main(void) { counter = (__VERIFIER_nondet_ulong() & 2UL) | 1UL; while (counter) counter ^= 2UL; return 0; }
