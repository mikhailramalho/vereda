// #1395: sum reads two ints and the call passes one (C17 7.16.1.1p2). On x86-64
// the missing one would be read from the register save area, inside it.
// RUN: -m64 --unwind 4
// RUN: -m32 --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[\w+\.array-bounds-violated\.1\]
#include <stdarg.h>
static int sum(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  int s = 0;
  for (int i = 0; i < n; i++)
    s += va_arg(ap, int);
  va_end(ap);
  return s;
}
int main(void)
{
  return sum(2, 1) == 100;
}
