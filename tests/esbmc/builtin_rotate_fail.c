#include <assert.h>

int main()
{
  assert(__builtin_rotateleft32(0x80000001u, 1) == 3);
  assert(__builtin_rotateright32(0x80000001u, 1) == 3);
  return 0;
}
// Imported from ESBMC regression/esbmc/builtin_rotate_fail
// RUN: --multi-property
// EXPECT: ^\s*FAILED\s+\[main\.assertion\.\d+\]\s+line +6\s
// EXPECT: ^VERIFICATION FAILED$
