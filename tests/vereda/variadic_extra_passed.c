// #1395: passing more arguments than the callee reads is defined.
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdarg.h>
extern void __VERIFIER_assert(int);
static int first(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  int v = va_arg(ap, int);
  va_end(ap);
  return v;
}
int main(void)
{
  __VERIFIER_assert(first(1, 7, 8.5, "unread", 9L) == 7);
  return 0;
}
