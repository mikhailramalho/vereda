// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
extern unsigned long __VERIFIER_nondet_ulong(void);
unsigned long counter;
int main(void) { counter = (__VERIFIER_nondet_ulong() & 2UL) | 1UL; while (counter) counter ^= 2UL; return 0; }
