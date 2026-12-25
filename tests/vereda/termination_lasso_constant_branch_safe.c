// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The twin of termination_lasso_constant_branch_false that always ends: n
// counts down from at most 7.
extern int __VERIFIER_nondet_int(void);
char nomsg = -1;
char a, b;
int main(void) {
  unsigned n = (unsigned)__VERIFIER_nondet_int() & 7u;
  while (n != 0) {
    a = nomsg != nomsg && a == nomsg ? nomsg : a;
    b = nomsg != nomsg && b == nomsg ? a : b;
    n = n - 1u;
  }
  return 0;
}
