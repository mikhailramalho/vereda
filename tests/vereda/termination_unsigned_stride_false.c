// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// A non-unit step visits only two offsets, both inside this object.
int main(void) {
  volatile char a[129];
  unsigned char i = 0;
  for (;;) {
    a[i] = 1;
    i += 128;
  }
}
