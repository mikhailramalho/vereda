// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate written prefix
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned a[1024];
  a[2] = 0;
  unsigned i = 1;
  while (i < 1024 && __VERIFIER_nondet_uint()) {
    a[i] = i + 1;
    ++i;
  }
  unsigned j = __VERIFIER_nondet_uint();
  if (1 <= j && j < i && a[j] != j + 1)
    reach_error();
  return 0;
}
