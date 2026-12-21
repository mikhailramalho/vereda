// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
#define CHECK(c) do { if (!(c)) reach_error(); } while (0)
int main(void) {
  {
    volatile uint8_t input = 0;
    uint8_t x = input;
    CHECK(__builtin_clzg(x, 8) == 8);
    CHECK(__builtin_ctzg(x, 8) == 8);
    for (unsigned i = 0; i < 8; ++i) {
      input = (uint8_t)((uint8_t)1 << i);
      x = input;
      CHECK(__builtin_clzg(x, 8) == 8 - 1 - i);
      CHECK(__builtin_ctzg(x, 8) == i);
      CHECK((__builtin_clz((unsigned)x) - 24) == 8 - 1 - i);
      CHECK(__builtin_ctz((unsigned)x) == i);
    }
  }
  {
    volatile uint16_t input = 0;
    uint16_t x = input;
    CHECK(__builtin_clzg(x, 16) == 16);
    CHECK(__builtin_ctzg(x, 16) == 16);
    for (unsigned i = 0; i < 16; ++i) {
      input = (uint16_t)((uint16_t)1 << i);
      x = input;
      CHECK(__builtin_clzg(x, 16) == 16 - 1 - i);
      CHECK(__builtin_ctzg(x, 16) == i);
      CHECK((__builtin_clz((unsigned)x) - 16) == 16 - 1 - i);
      CHECK(__builtin_ctz((unsigned)x) == i);
    }
  }
  {
    volatile uint32_t input = 0;
    uint32_t x = input;
    CHECK(__builtin_clzg(x, 32) == 32);
    CHECK(__builtin_ctzg(x, 32) == 32);
    for (unsigned i = 0; i < 32; ++i) {
      input = (uint32_t)((uint32_t)1 << i);
      x = input;
      CHECK(__builtin_clzg(x, 32) == 32 - 1 - i);
      CHECK(__builtin_ctzg(x, 32) == i);
      CHECK((__builtin_clz((unsigned)x) - 0) == 32 - 1 - i);
      CHECK(__builtin_ctz((unsigned)x) == i);
    }
  }
  {
    volatile uint64_t input = 0;
    uint64_t x = input;
    CHECK(__builtin_clzg(x, 64) == 64);
    CHECK(__builtin_ctzg(x, 64) == 64);
    for (unsigned i = 0; i < 64; ++i) {
      input = (uint64_t)((uint64_t)1 << i);
      x = input;
      CHECK(__builtin_clzg(x, 64) == 64 - 1 - i);
      CHECK(__builtin_ctzg(x, 64) == i);
      CHECK(__builtin_clzll((unsigned long long)x) == 64 - 1 - i);
      CHECK(__builtin_ctzll((unsigned long long)x) == i);
    }
  }
  return 0;
}
