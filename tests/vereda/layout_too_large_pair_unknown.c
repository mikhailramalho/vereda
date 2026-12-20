// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Each array fits in a 32-bit address space but the two together do not:
// with no feasible layout the failure below would vanish, so Vereda refuses
// them.
void reach_error(void) { __builtin_abort(); }
char a[0x7ffff000], b[0x7ffff000];
int main(void) {
  if (a[0] == 0 && b[0] == 0)
    reach_error();
  return 0;
}
