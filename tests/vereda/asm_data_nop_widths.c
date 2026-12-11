// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
int main(void) {
  __asm__ __volatile__(".word 0x9066; .long 0x00401f0f; .byte 0x90" : : : "cc");
  return 0;
}
