// RUN: --property-file %S/properties/termination.prp --unwind 5
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// Past the bound, the bounded loop's iteration starts from any contents of
// the array it writes (#363): the tenth iteration sets a[9], after which
// the second loop never ends, so the walk must not keep a[9] at 0.
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  int a[16] = {0};
  unsigned n = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n && i < 16; i++)
    a[i] = i == 9;
  while (a[9])
    ;
  return 0;
}
