// RUN: --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The counter reaches 255 before it can wrap.
int main(void) {
  for (unsigned char c = 0; c < 255; c++)
    ;
  return 0;
}
