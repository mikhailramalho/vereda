// RUN: -m32 --incremental-bmc --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp -DBAD_ENTRY
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp -DBAD_ENTRY
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int x[2];

int main(void) {
#ifdef BAD_ENTRY
  x[1] = 9;
#endif
  for (int i = 0; i < 3000; ++i) {
    if (i >= 12 && __VERIFIER_nondet_int())
      break;
    if (__VERIFIER_nondet_int())
      x[1] = x[1] / 3 * 3;
#ifndef BAD_ENTRY
    // A write through another name may violate the proposed bound.
    int *p = __VERIFIER_nondet_int() ? &x[0] : &x[1];
    *p = 9;
#endif
  }
  if (x[1] > 4)
    reach_error();
}
