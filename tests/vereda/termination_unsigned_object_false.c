// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// Every value of the narrow counter is inside this object: wrap is defined.
int main(void) {
  volatile char a[256] = {1};
  unsigned char i = 0;
  for (;;) {
    a[i] = 1;
    ++i;
  }
}
