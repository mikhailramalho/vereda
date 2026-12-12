// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: Dropped loop invariant candidate .*\n.*Dropped loop invariant candidate .*\n.*Dropped loop invariant candidate
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Three counters under mutually exclusive branches each get a wrong [0,3)
// range from a non-stopping __VERIFIER_assert. At most one increments per
// iteration, so no single model refutes two of them; the step refutes all
// three individually on the same solver in one walk instead of three.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  int a = 0, b = 0, c = 0;
  while (__VERIFIER_nondet_uint()) {
    switch (__VERIFIER_nondet_uint()) {
    case 0:
      __VERIFIER_assert(a < 2);
      a++;
      break;
    case 1:
      __VERIFIER_assert(b < 2);
      b++;
      break;
    case 2:
      __VERIFIER_assert(c < 2);
      c++;
      break;
    }
    if (a == 3 && b == 3 && c == 3)
      reach_error();
  }
}
