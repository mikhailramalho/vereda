// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Inductive step division abstraction UNSAT
extern unsigned long __VERIFIER_nondet_ulong(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  for (unsigned j = 0; j < 100; ++j) {
    unsigned long n = __VERIFIER_nondet_ulong();
    if (n > 31) continue;
    // The first loop takes ceil(n/3) steps and the second takes floor(n/3).
    unsigned long q = n / 3;
    unsigned long tail = n - 3 * q;
    unsigned long k = n - q - (tail != 0);
    if (tail > 2 || (j < q && k <= j))
      reach_error();
  }
}
