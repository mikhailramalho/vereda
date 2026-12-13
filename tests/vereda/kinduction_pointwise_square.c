// RUN: -m32 --incremental-bmc --k-induction --no-summarize-array-loops --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --no-summarize-array-loops --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 128) return 0;
  unsigned long long a[128], i;
  // Force byte storage, exercising the composed summaries' reconstruction.
  ((unsigned char *)a)[0] = 0;
  for (i = 0; i < n; ++i) a[i] = (i - 1) * (i - 1);
  for (i = 0; i < n; ++i) a[i] += i;
  for (i = 0; i < n; ++i) a[i] += i;
  for (i = 0; i < n; ++i) a[i] -= 1;
  for (i = 0; i < n; ++i)
    if (a[i] != i * i) reach_error();
  return 0;
}
