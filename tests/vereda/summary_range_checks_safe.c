// RUN: -m32 -DCOUNT=6 --property-file %S/properties/no-overflow.prp --solver z3
// RUN: -m64 -DCOUNT=6 --property-file %S/properties/no-overflow.prp --solver z3
// RUN: -m32 -DCOUNT=4096 --property-file %S/properties/no-overflow.prp --solver z3
// RUN: -m64 -DCOUNT=4096 --property-file %S/properties/no-overflow.prp --solver z3
// EXPECT: Summarised 1 array loop
// EXPECT: Walk time: .*\(0 checks,
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A free-index read must retain the signed range of the entry array.
// The second call reads the first call's lambda; the large configuration
// exceeds the bounded-unrolling work budget. Only the last cell can fail.
#ifndef COUNT
#define COUNT 6
#endif
static int a[COUNT] = {[0] = -6, [1] = 2, [COUNT - 1] = 6};
__attribute__((noinline)) void scale(int *p) {
  for (int i = 0; i < COUNT; ++i)
    p[i] = p[i] * 255;
}
int main(void) {
  scale(a);
  scale(a);
  return a[0] != -390150;
}
