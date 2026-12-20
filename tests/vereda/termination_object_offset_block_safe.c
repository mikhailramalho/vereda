// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=4
// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=-4
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=4
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=-4
// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=2
// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=-2
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=2
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=-2
// EXPECT: ^TRUE$
// Every backedge crosses the byte window covering the even stride.
__attribute__((noinline)) static void scan(char *p, unsigned *count) {
  for (;;) {
    if (p[0] == 42 || p[1] == 42
#if STRIDE == 4 || STRIDE == -4
        || p[2] == 42 || p[3] == 42
#endif
    )
      return;
    ++*count;
    p += STRIDE;
  }
}
int main(void) {
  char a[20] = {0};
  unsigned count = 0;
  a[STRIDE > 0 ? 13 : 1] = 42;
  for (unsigned i = 0; i < 2; ++i)
    scan(a + (STRIDE > 0 ? 1 : 13), &count);
  return count != 24 / (STRIDE > 0 ? STRIDE : -STRIDE);
}
