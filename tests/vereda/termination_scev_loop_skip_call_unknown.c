// RUN: --property-file %S/properties/termination.prp --unwind 5
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// Past the bound, the bounded loop's iteration calls spin from any i
// (#363), which reaches spin's endless loop as the ninth iteration does.
extern unsigned __VERIFIER_nondet_uint(void);

static void spin(unsigned i) {
  while (i > 7)
    i = i | 8;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; i++)
    spin(i);
  return 0;
}
