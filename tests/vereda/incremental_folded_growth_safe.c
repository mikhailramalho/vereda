// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3 --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Nested constant work exceeds the old shared iteration allowance.
extern void reach_error(void);
int main(void) {
  unsigned x = 1;
  for (unsigned i = 0; i < 2000; ++i) {
    for (unsigned j = 0; j < 3; ++j)
      x = (x * 33 + i + j) % 65521;
  }
  if (x != 27374)
    reach_error();
  return 0;
}
