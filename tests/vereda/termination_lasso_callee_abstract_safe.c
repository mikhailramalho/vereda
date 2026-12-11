// RUN: -m32 --property termination --unwind 5
// RUN: -m64 --property termination --unwind 5
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Havocing the caller phis independently would invent unequal arguments.
extern unsigned __VERIFIER_nondet_uint(void);
static void equal(unsigned a, unsigned b) { while (a != b) {} }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), x = 0;
  for (unsigned i = 0; i < n; i = i + 1) {
    equal(i, x);
    x = x + 1;
  }
  return 0;
}
