// A straight-line helper returns one component of the affine update.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 2 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 2 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
__attribute__((noinline)) static unsigned inc(unsigned x) {
  return x + 2;
}
int main(void) {
  unsigned a = 0, b = 0, c = 0;
  while (__VERIFIER_nondet_uint()) {
    a = inc(a);
    b += 2;
    c += 3;
  }
  if (a + b != c)
    reach_error();
  return 0;
}
