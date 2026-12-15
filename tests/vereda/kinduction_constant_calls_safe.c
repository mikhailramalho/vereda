// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 128
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 128
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by base case \(complete unwinding\)
// Fixed-trip reductions can finish in the base case when their step is
// inconclusive. A finite cut must still get its first induction attempt.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned sum(unsigned *a) {
  unsigned result = 0;
  for (unsigned i = 0; i < 64; ++i)
    result += a[i];
  return result;
}
int main(void) {
  unsigned a[64];
  for (unsigned i = 0; i < 64; ++i)
    a[i] = __VERIFIER_nondet_uint();
  unsigned first = sum(a);
  unsigned tmp = a[0]; a[0] = a[1]; a[1] = tmp;
  unsigned second = sum(a);
  tmp = a[1]; a[1] = a[63]; a[63] = tmp;
  if (first != second || first != sum(a))
    reach_error();
  return 0;
}
