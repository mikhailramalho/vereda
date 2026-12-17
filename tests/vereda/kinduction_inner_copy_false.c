// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The first outer iteration changes the array. Its second visit must
// still check the representative store's body from the changed state.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned a[2048] = {0};
  while (__VERIFIER_nondet_uint()) {
    for (unsigned i = 0; i < 2048; ++i) {
      if (i == 1024 && a[i])
        reach_error();
      a[i] = 1;
    }
  }
}
