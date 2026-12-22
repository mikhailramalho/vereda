// RUN: --unwind 2 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
int main(void) { while (__VERIFIER_nondet_int()) {} return 0; }
