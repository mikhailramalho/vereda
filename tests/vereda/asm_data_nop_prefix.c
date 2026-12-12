// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
int main(void) {
  __asm__ __volatile__(".byte 0x66,0x66,0x90" : : : "cc");
  return 0;
}
