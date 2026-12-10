// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-inductive-step 3 --max-k-step 32
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-inductive-step 3 --max-k-step 32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Retiring all entry loops does not discharge an open recursion obligation.
extern void abort(void);
void reach_error(void) { abort(); }
void descend(unsigned n) {
  if (n == 0) reach_error();
  else descend(n - 1);
}
int main(void) {
  unsigned x = 0;
  for (unsigned i = 0; i < 2; ++i) ++x;
  for (unsigned j = 0; j < 2; ++j) ++x;
  if (x == 4) descend(12);
  return 0;
}
