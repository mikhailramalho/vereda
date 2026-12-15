// RUN: -m32 --property-file %S/properties/no-overflow.prp --solver z3
// RUN: -m64 --property-file %S/properties/no-overflow.prp --solver z3
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A wrapped product lies in {0, INT_MIN}; that value range cannot prove
// that the multiplication itself is free of overflow.
static int a[4096] = {[4095] = 1};
__attribute__((noinline)) void scale(int *p) {
  for (int i = 0; i < 4096; ++i)
    p[i] = p[i] * (-2147483647 - 1);
}
int main(void) {
  scale(a);
  return 0;
}
