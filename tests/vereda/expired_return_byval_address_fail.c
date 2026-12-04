// RUN: -m64 --property valid-memsafety
// RUN: -m32 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: accessed expired variable pointer

#include <stdint.h>
struct Big { unsigned char bytes[64]; };
__attribute__((noinline)) static uintptr_t expired(struct Big value) {
  return (uintptr_t)value.bytes;
}
int main(void) {
  struct Big input = {{0}};
  return *(volatile unsigned char *)expired(input);
}
