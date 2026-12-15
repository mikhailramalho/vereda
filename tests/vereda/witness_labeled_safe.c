// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: type: loop_invariant
// EXPECT-NOT: VERIFICATION FAILED
// A label is the immediate AST parent of each while, as in string_concat-noarr.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int i = 0;
L1:
  while (__VERIFIER_nondet_int() && i < 10) {
    ++i;
  }
  if (i >= 2)
    return 0;
  int j = 0;
L2:
  while (__VERIFIER_nondet_int() && i < 10) {
    ++i;
    ++j;
  }
  if (j >= 2)
    return 0;
  if (i >= 4)
    reach_error();
  return 0;
}
