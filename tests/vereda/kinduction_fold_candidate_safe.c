// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by base case .* at bound 1$
// EXPECT-NOT: Bound 1 too small
// EXPECT-NOT: Solving inductive step
// Inlining exposes a[2] and suggests i < 2. At the final header i == 2
// refutes that candidate. The base walk can still reach the caller at k = 1.
void reach_error(void) { __builtin_trap(); }
static void fill(int *a, int n) {
  for (int i = 0; i < n; ++i) {
    a[i] = 0;
    for (int j = 0; j < 4; ++j)
      a[i] += j;
  }
}
int main(void) {
  int a[2];
  fill(a, 2);
  if (a[1] != 6)
    reach_error();
  return 0;
}
