// A code pointer must name the beginning of a function.
// RUN: -m32
// RUN: -m64
// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: nonzero offset in function pointer
// EXPECT: ^VERIFICATION FAILED$
static int target(void) { return 1; }
int main(void) {
  int (*f)(void) = (int (*)(void))((char *)&target + 1);
  return f();
}
