// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$

__attribute__((noinline)) static unsigned char *expired(void) {
  unsigned char x;
  return &x;
}
int main(void) { return *(volatile unsigned char *)expired(); }
