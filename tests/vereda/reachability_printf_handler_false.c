// A handler registered for a printf conversion is the program's code.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <printf.h>
#include <stdio.h>
extern void reach_error(void);
static int s;
static int handler(FILE *f, const struct printf_info *i, const void *const *a) {
  s = 1;
  return 0;
}
static int arguments(const struct printf_info *i, size_t n, int *t, int *z) {
  if (n)
    t[0] = PA_INT;
  return 1;
}
static struct {
  printf_function *f;
  printf_arginfo_size_function *a;
} volatile r = {handler, arguments};
int main(void) {
  register_printf_specifier('Y', r.f, r.a);
  char b[64];
  snprintf(b, 64, "%Y", 1);
  if (s)
    reach_error();
  s = 0;
  return 0;
}
