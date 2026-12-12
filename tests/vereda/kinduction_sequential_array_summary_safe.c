// RUN: -m32 --incremental-bmc --k-induction --no-summarize-array-loops --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --no-summarize-array-loops --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate written prefix
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
// The second step must retain the whole array written by the first loop.
// The mask for i % 2 needs the exact indexed value at the reader.
void reach_error(void) { __builtin_trap(); }
static void fill(unsigned *a) {
  unsigned i = 0;
  while (i < 1000) {
    a[i] = i % 2;
    ++i;
  }
}
static void check(const unsigned *a) {
  unsigned i = 0;
  while (i < 1000) {
    if (a[i] != i % 2)
      reach_error();
    ++i;
  }
}
int main(void) {
  unsigned a[1000];
  fill(a);
  check(a);
  return 0;
}
