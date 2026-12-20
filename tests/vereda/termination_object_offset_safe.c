// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=1
// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=-1
// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=3
// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=-3
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=1
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=-1
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=3
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DSTRIDE=-3
// EXPECT: ^TRUE$
// Two pointer formals and a nonzero sentinel defeat the fixed-cell audit.
// The byte access occurs on every iteration, including nested-loop entries.
__attribute__((noinline)) static void scan(char *p, unsigned *count) {
  while (*p != 42) {
    *count += 1;
    p += STRIDE;
  }
}
int main(void) {
  char a[16] = {0};
  unsigned count = 0;
  a[STRIDE > 0 ? 12 : 0] = 42;
  for (unsigned i = 0; i < 2; ++i)
    scan(a + (STRIDE > 0 ? 0 : 12), &count);
  return count != 24 / (STRIDE > 0 ? STRIDE : -STRIDE);
}
