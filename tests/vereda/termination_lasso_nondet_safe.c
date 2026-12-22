// RUN: --unwind 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
extern int __VERIFIER_nondet_int(void);
int main(void) { unsigned x = 1; while (__VERIFIER_nondet_int() && x) { x = 0; } return 0; }
