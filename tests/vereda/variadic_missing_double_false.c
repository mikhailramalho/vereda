// #1395: as variadic_missing_int_false, for a double, which x86-64 passes in an SSE
// register, and a pointer after it.
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[\w+\.array-bounds-violated\.1\]
#include <stdarg.h>
static double first(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  const char *s = va_arg(ap, const char *);
  double d = va_arg(ap, double);
  va_end(ap);
  return d + *s;
}
int main(void)
{
  return first(2, "a") == 100;
}
