// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
int main(void) {
  int next = 0, high = 410;
  while (next < 800000) {
    if (next >= 400)
      high++;
    next++;
  }
  if (next + 10 != high) reach_error();
}
