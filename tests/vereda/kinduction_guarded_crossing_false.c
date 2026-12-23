// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The proposed equality fails when the counter first reaches the threshold.
extern void reach_error(void);
int main(void) {
  int i = 0, bound = 3;
  while (i < 9) {
    if (i >= 4)
      bound++;
    i++;
  }
  if (i != bound) reach_error();
}
