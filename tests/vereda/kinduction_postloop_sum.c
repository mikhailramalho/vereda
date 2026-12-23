// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The sum wraps at its original unsigned width. The bound comes from outside the loop.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), x = n, y = 0;
  for (unsigned i = 0; i < 3000000; i++)
    if (__VERIFIER_nondet_uint()) {
      y = __VERIFIER_nondet_uint();
      x = (__VERIFIER_nondet_uint() & n) - y;
    }
  if (x + y > n) reach_error();
}
