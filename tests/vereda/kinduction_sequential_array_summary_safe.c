// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
// MODE: KNOWNBUG
// The second step must retain the whole array written by the first loop.
// An arbitrary exit transition forgets writes from earlier iterations.
extern void abort(void);
void reach_error(void) { abort(); }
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
