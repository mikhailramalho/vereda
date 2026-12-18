// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned a[4], count = 0;
  unsigned choice = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 4; ++i) {
    a[i] = i + 1;
    if (i > 0 && count < 1 && choice) {
      a[i] = 0;
      count += 1;
    }
    unsigned *alias = a; if (i == 1) alias[0] = 0;
  }
  unsigned seen = 0;
  for (unsigned i = 0; i < 4; ++i)
    seen += a[i] == 0;
  if (seen != count) reach_error();
  return 0;
}
