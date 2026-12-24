// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

unsigned a[2];

int main(void) {
  a[__VERIFIER_nondet_uint() & 1] = __VERIFIER_nondet_uint();
  // The saved load and the final read of a[1] have different meanings.
  unsigned saved = a[1];
  a[0] = saved;
  a[1] = 0;
  for (unsigned i = 0; i < 1000000; ++i) {
    if (__VERIFIER_nondet_uint()) {
      a[1] = __VERIFIER_nondet_uint();
      a[0] = (__VERIFIER_nondet_uint() & saved) - a[1];
    }
  }
  if (a[0] + a[1] > saved)
    reach_error();
}
