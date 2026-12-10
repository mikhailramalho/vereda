// #1395: the safe twin of the variadic_missing_*_false tests: every argument read was
// passed, in registers and past them, a struct of two registers among them.
// RUN: -m64 --unwind 10
// RUN: -m32 --unwind 10
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdarg.h>
extern void __VERIFIER_assert(int);
struct pair
{
  long a;
  double b;
};
static double sum(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  double s = 0;
  for (int i = 0; i < n; i++)
    s += va_arg(ap, int);
  for (int i = 0; i < n; i++)
    s += va_arg(ap, double);
  struct pair p = va_arg(ap, struct pair);
  s += p.a + p.b + *va_arg(ap, const char *);
  s += va_arg(ap, long double);
  va_end(ap);
  return s;
}
int main(void)
{
  struct pair p = {100, 200.0};
  double s = sum(9, 1, 2, 3, 4, 5, 6, 7, 8, 9, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, p, "A",
                 1000.0L);
  __VERIFIER_assert(s == 45 + 45 + 300 + 65 + 1000);
  return 0;
}
