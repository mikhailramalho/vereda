// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
extern unsigned long __VERIFIER_nondet_ulong(void);
unsigned long counter;
int main(void) { counter = (__VERIFIER_nondet_ulong() & 2UL) | 1UL; while (counter) counter >>= 1; return 0; }
