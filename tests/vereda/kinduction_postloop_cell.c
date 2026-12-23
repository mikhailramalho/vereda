// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp -DGLOBAL
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp -DGLOBAL
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
extern void abort(void);
#ifdef GLOBAL
int x[2];
#endif

int main(void) {
#ifndef GLOBAL
  int x[2];
  // The indexed write keeps the array in memory through IR preparation.
  x[__VERIFIER_nondet_int() & 1] = 1;
#endif
  x[1] = 0;
  for (int i = 0; i < 3000; ++i) {
    if (__VERIFIER_nondet_int()) {
      x[1] = __VERIFIER_nondet_int();
      if (x[1] < -100 || x[1] > 100)
        abort();
    }
    x[1] = x[1] / 3 * 3;
  }
  if (x[1] < -1000 || x[1] > 1000)
    reach_error();
}
