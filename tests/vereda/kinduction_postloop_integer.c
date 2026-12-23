// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
extern void abort(void);

int main(void) {
  int x = 0;
  for (int i = 0; i < 3000; ++i) {
    if (__VERIFIER_nondet_int()) {
      x = __VERIFIER_nondet_int();
      if (!(x >= -100 && x <= 100))
        abort();
    }
    x = x / 3 * 3;
  }
  if (x < -1000 || x > 1000)
    reach_error();
}
