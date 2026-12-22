// RUN: -m32 --property-file %S/properties/termination.prp --unwind 2
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
extern unsigned __VERIFIER_nondet_uint(void);
#ifdef NATIVE_MODE
unsigned __VERIFIER_nondet_uint(void) { return 64; }
#endif
int main(void) {
  unsigned x = 0, y = __VERIFIER_nondet_uint() & 192u;
  // Both counters change parity. Their difference keeps its low seven bits.
  while (x != y) {
    x += 129u;
    ++y;
  }
  return 0;
}
