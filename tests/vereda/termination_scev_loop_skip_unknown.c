// RUN: --property-file %S/properties/termination.prp --unwind 5
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// The first loop, which SCEV bounds, is walked past the bound from any
// state (#363); the paths that leave it there still reach the second loop,
// which never ends when the first counted more than 7 odd numbers.
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), s = 0;
  for (unsigned i = 0; i < n; i++)
    s += __VERIFIER_nondet_uint() & 1;
  while (s > 7)
    s = s | 8;
  return 0;
}
