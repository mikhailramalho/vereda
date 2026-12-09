// RUN: --property termination --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
int main(void) { while (__VERIFIER_nondet_int()) {} return 0; }
