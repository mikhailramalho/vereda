// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate written prefix
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  int a[1024];
  a[0] = 0;
  unsigned i = 1;
  while (i < 1024 && __VERIFIER_nondet_uint()) {
    a[i] = __VERIFIER_nondet_uint() ? 17 : (int)(i % 13);
    ++i;
  }

  unsigned j = __VERIFIER_nondet_uint();
  if (j >= 1 && j < i && (a[j] < 0))
    reach_error();
  unsigned k = __VERIFIER_nondet_uint();
  if (k >= 1 && k < i && a[k] < 0)
    reach_error();
  return 0;
}
