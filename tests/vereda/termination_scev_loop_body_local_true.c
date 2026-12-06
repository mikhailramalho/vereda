// RUN: -m32 --max-k-step 8 --property-file %S/properties/termination.prp
// RUN: -m64 --max-k-step 8 --property-file %S/properties/termination.prp
// EXPECT: Walking main
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
// The outer symbolic count needs an arbitrary-iteration transition, while
// the memory-dependent inner scan needs walking (the masked index keeps the
// object-size bound from counting it). The array's lifetime and
// initialization in each iteration must keep the known-only transition.
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), total = 0;
  for (unsigned i = 0; i < n; ++i) {
    int a[4] = {1, 2, 0, 3};
    unsigned j = 0;
    while (a[j & 3])
      ++j;
    total += j;
  }
  return total;
}
