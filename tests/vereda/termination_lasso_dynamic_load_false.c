// From #1750
// RUN: -m32 --property-file %S/properties/termination.prp --unwind 12
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 12
// RUN: -m32 --property-file %S/properties/termination.prp --unwind 12 --ub-uninit-check
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 12 --ub-uninit-check
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Masking maps position 4 back to slot 0.
unsigned next[4] = {1, 2, 3, 4};
unsigned pos;
int main(void) {
  while (pos != 5)
    pos = next[pos & 3];
  return 0;
}

// Vereda: unmet EXPECT: ^FALSE_TERMINATION$
// MODE: FUTURE
// Vereda: verdict FAILED
