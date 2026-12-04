#include <assert.h>

int main()
{
  assert(__builtin_abs(-3) == 3);
  assert(__builtin_labs(-3l) == -3);
  return 0;
}
// Imported from ESBMC regression/esbmc/builtin_abs_fail
// RUN: --multi-property
// EXPECT: ^\s*FAILED\s+\[main\.assertion\.\d+\]\s+line +6\s
// EXPECT: ^VERIFICATION FAILED$
