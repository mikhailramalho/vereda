// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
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
