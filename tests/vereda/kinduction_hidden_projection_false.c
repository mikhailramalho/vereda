// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Two iterations with j = 999999 reach the error.
int __VERIFIER_nondet_int(void);
void reach_error(void);

int main(void) {
  int i = 0, k = 0;
  while (i < 1000000) {
    int j = __VERIFIER_nondet_int();
    if (j < 1 || j >= 1000000)
      return 0;
    i += j;
    k++;
  }
  if (k > 1)
    reach_error();
  return 0;
}
