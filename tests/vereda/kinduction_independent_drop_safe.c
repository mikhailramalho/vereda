// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate .*\n.*Dropped loop invariant candidate .*\n.*Dropped loop invariant candidate
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Three counters under mutually exclusive branches each get a wrong [0,3)
// range, refuted together in one step walk. Two tied counters p and q keep
// their holding equality candidate and prove the program safe at bound 1.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  int a = 0, b = 0, c = 0, p = 0, q = 0;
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
    p++;
    q++;
    if (p != q)
      reach_error();
  }
  return 0;
}
