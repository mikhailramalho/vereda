// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: Summarised 3 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first iteration proposes a modular delta. The second loop can
// choose either branch syntactically, but every input element equals x.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 1023u;
  unsigned x = __VERIFIER_nondet_uint() & 7u, init = __VERIFIER_nondet_uint();
  unsigned a[1024], total[1];
  total[0] = init;
  for (unsigned i = 0; i < n; ++i)
    a[i] = x;
  for (unsigned i = 0; i < n; ++i)
    if (a[i] == x)
      total[0] += a[i];
    else
      total[0] *= a[i];
  for (unsigned i = 0; i < n; ++i)
    total[0] -= 7;
  if (total[0] != init + n * x - n * 7)
    reach_error();
}
