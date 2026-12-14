// From #1750
// RUN: -m32 --property-file %S/properties/termination.prp --unwind 12
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 12
// RUN: -m32 --property-file %S/properties/termination.prp --unwind 12 --ub-uninit-check
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 12 --ub-uninit-check
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The position repeats after four steps. The high byte of the last
// element must participate even when the current store targets slot 0.
unsigned counts[4];
unsigned pos;
static void step(unsigned i) {
  counts[i & 3] ^= (i == 3 ? 0x1000000u : 0);
}
int main(void) {
  while (counts[3] != 0x2000000u) {
    step(pos);
    pos = (pos + 1) & 3;
  }
  return 0;
}

// Vereda: unmet EXPECT: ^FALSE_TERMINATION$
// MODE: FUTURE
// Vereda: verdict FAILED
