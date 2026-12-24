// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  int a[1024];
  a[0] = 0;
  unsigned i = 1;
  while (i < 1024 && __VERIFIER_nondet_uint()) {
    a[i] = a[i - 1] + (i == 4 ? 2 : 1);
    ++i;
  }

  unsigned j = __VERIFIER_nondet_uint();
  if (j >= 1 && j < i && (a[j] != (int)j))
    reach_error();

  return 0;
}
