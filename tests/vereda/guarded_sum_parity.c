// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Main proves this by ordinary induction. A folded total loses the parity.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) { unsigned a[100000], n = __VERIFIER_nondet_uint() % 100001, s = 0;
for (unsigned i = 0; i < n; ++i) a[i] = __VERIFIER_nondet_uint();
for(unsigned i=0;i<n;++i) if (a[i] > 7) s += 2; if (s % 2) reach_error(); return 0; }
