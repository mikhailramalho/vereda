// RUN: -m32 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int limit = __VERIFIER_nondet_int();
  int start = __VERIFIER_nondet_int();
  if (start < 1 || start >= 10000 || limit >= 10000) return 0;
  for (int k = 1; k < limit; ++k) {
    for (int j = start; j < limit; ++j)
      if (j < 1) reach_error();
    if (__VERIFIER_nondet_int()) ++start;
  }
  return 0;
}
