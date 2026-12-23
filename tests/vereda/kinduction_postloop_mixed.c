// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

unsigned active[2];

int main(void) {
  unsigned x[2];
  x[__VERIFIER_nondet_uint() & 1] = 0;
  active[__VERIFIER_nondet_uint() & 1] = 0;
  unsigned n = __VERIFIER_nondet_uint();
  unsigned y = 0;
  x[1] = 1;
  for (unsigned i = 0; i < 1000000; ++i) {
    if (__VERIFIER_nondet_uint()) {
      y = __VERIFIER_nondet_uint();
      x[1] = (__VERIFIER_nondet_uint() & n) - y;
      active[1] = 1;
    }
  }
  // The sum wraps at its original width. The bound may fail before activation.
  if (active[1] && x[1] + y > n)
    reach_error();
}
