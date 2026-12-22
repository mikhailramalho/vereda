// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
extern unsigned __VERIFIER_nondet_uint(void);
#ifdef NATIVE_MODE
unsigned __VERIFIER_nondet_uint(void) { return 128; }
#endif
int main(void) {
  unsigned x = 0, y = __VERIFIER_nondet_uint() & 192u;
  // Only equal residues reach the loop.
  if (y == 64u || y == 192u)
    return 0;
  while (x != y) {
    x += 129u;
    ++y;
  }
  return 0;
}
