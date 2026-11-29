// A short conditional reduction inside a large output loop: CRC-32's table.
// RUN: --unwind 10
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stddef.h>
#include <stdint.h>
extern void __VERIFIER_assert(int);
static uint32_t table[256];
int main(void) {
  for (size_t i = 0; i < 256; ++i) {
    uint32_t crc = (uint32_t)i;
    for (unsigned j = 0; j < 8; ++j)
      crc = (crc >> 1) ^ ((crc & 1) ? UINT32_C(0xedb88320) : 0);
    table[i] = crc;
  }
  __VERIFIER_assert(table[0] == UINT32_C(0x00000000));
  __VERIFIER_assert(table[1] == UINT32_C(0x77073096));
  __VERIFIER_assert(table[127] == UINT32_C(0xc0ba6cad));
  __VERIFIER_assert(table[255] == UINT32_C(0x2d02ef8d));
}
