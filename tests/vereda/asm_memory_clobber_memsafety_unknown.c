// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may write memory at
// Under memory-safety checking an inline asm that may write memory stays
// refused: making an object unknown does not check that the write is inside
// a live object, and this one is past the end of buf (#1370).
int main(void) {
  char buf[4];
  char *p = buf;
  __asm__ __volatile__("movb $1, 4(%0)" : : "r"(p) : "memory");
  return 0;
}
