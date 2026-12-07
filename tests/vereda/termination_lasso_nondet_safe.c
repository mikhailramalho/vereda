// RUN: --property termination --unwind 3
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
extern int __VERIFIER_nondet_int(void);
int main(void) { unsigned x = 1; while (__VERIFIER_nondet_int() && x) { x = 0; } return 0; }
