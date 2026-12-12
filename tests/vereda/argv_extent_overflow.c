// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: pointer arithmetic overflow
// EXPECT: ^FALSE_DEREF$
// Bounding argc must not hide a real overflow past argv: every index here
// is positive and its byte offset exceeds PTRDIFF_MAX.
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(int argc, char **argv) {
  unsigned long bits = sizeof(char *) * 8, offset = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(offset >= 1UL << (bits - 3) && offset < 1UL << (bits - 2));
  return argv[argc + offset] != 0;
}
