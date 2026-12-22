// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL
// A read-only write inside a loop cannot justify deleting the odd backedges.
// This is a proof-refusal test. Native execution diagnoses the store.
extern int __VERIFIER_nondet_int(void);
const unsigned fixed = 42;
int main(void) {
  unsigned n = (unsigned)__VERIFIER_nondet_int() & 63;
  for (unsigned i = 0; i != n; i += 2)
    if (n & 1)
      *(unsigned *)&fixed = 0;
  return 0;
}
