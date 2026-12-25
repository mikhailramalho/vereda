// RUN: -m32 --property termination --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property termination --incremental-bmc --k-induction --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// nomsg != nomsg folds to false and InstCombine fills the dead arms with
// poison behind br i1 false. No run enters them, so the prepared-IR audit
// follows the constant; n & 3 then repeats.
extern int __VERIFIER_nondet_int(void);
char nomsg = -1;
char a, b;
int main(void) {
  unsigned n = (unsigned)__VERIFIER_nondet_int();
  while (n != 0) {
    a = nomsg != nomsg && a == nomsg ? nomsg : a;
    b = nomsg != nomsg && b == nomsg ? a : b;
    n = n & 3u;
  }
  return 0;
}
