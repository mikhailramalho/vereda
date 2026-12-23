// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Summarised
// The copy can use a written prefix, but the initializer reads an earlier
// output two cells back. Keep this outside the previous-cell summary.
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int a[2048], b[2048];
  for (int i = 0; i < 2048; ++i)
    a[i] = i >= 2 ? a[i - 2] : 1;
  for (int i = 0; i < 2048; ++i)
    b[i] = a[i];
  if (b[1024] != a[1024])
    reach_error();
}
