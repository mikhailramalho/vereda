// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// One iteration of each loop reaches the error; labels must not hide that path.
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
  if (i >= 2)
    reach_error();
  return 0;
}
