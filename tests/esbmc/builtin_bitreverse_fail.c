#include <assert.h>

int main()
{
  assert(__builtin_bitreverse16(0x1234) == 0x2c48);
  assert(__builtin_bitreverse16(0x1234) == 0x4321);
  return 0;
}
// Imported from ESBMC regression/esbmc/builtin_bitreverse_fail
// RUN: --multi-property
// EXPECT: ^\s*FAILED\s+\[main\.assertion\.\d+\]\s+line +6\s
// EXPECT: ^VERIFICATION FAILED$
