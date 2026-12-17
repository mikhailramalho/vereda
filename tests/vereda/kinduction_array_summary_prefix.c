// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The reader needs the mask on each independent nondeterministic value.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned a[2049];
  for (unsigned i = 0; i < 2048; ++i)
    a[i + 1] = __VERIFIER_nondet_uint() & 15;
  while (__VERIFIER_nondet_uint()) {
    unsigned j = __VERIFIER_nondet_uint() % 2048;
    if (a[j + 1] > 15)
      reach_error();
  }
}
