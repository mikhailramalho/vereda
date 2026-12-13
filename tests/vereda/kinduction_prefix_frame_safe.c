// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate unchanged outside prefix
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The index may skip a slot. No earlier store can have reached a[i].
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned a[1024] = {0};
  unsigned i = 0;
  while (i < 1024) {
    if (a[i] != 0)
      reach_error();
    a[i] = __VERIFIER_nondet_uint();
    i += 1 + (__VERIFIER_nondet_uint() & 1);
  }
  return 0;
}
