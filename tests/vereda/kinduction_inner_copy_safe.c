// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned a[2048], b[2048];
  while (__VERIFIER_nondet_uint()) {
    unsigned j = __VERIFIER_nondet_uint() % 2048;
    a[j] = __VERIFIER_nondet_uint();
    for (unsigned i = 0; i < 2048; ++i)
      b[i] = a[i];
    if (a[j] != b[j])
      reach_error();
  }
}
