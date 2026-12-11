// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
int main(void) {
  __asm__ __volatile__(".byte 0x0f,0x1f,0x44,0x00,0x00" : : : "cc");
  return 0;
}
