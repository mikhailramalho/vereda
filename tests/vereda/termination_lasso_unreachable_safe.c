// RUN: --unwind 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
extern void __VERIFIER_assume(int);
int main(void) { __VERIFIER_assume(0); while (1) {} }
