// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: accessed expired variable pointer

struct Big { unsigned char bytes[64]; };
__attribute__((noinline)) static unsigned char *expired(struct Big value) {
  return value.bytes;
}
int main(void) {
  struct Big input = {{0}};
  return *(volatile unsigned char *)expired(input);
}
