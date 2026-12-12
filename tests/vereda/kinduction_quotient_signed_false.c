// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Inductive step division abstraction SAT; solving exact step
extern long __VERIFIER_nondet_long(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  for (unsigned j = 0; j < 100; ++j) {
    long n = __VERIFIER_nondet_long();
    if (n >= 0) return 0;
    long limit = __VERIFIER_nondet_long();
    if (limit >= 0 && n / -3 > limit && j >= 8)
      reach_error();
  }
}
