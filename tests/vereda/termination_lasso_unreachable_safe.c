// RUN: --property termination --unwind 2
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
extern void __VERIFIER_assume(int);
int main(void) { __VERIFIER_assume(0); while (1) {} }
