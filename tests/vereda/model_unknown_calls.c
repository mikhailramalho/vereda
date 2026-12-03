// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// wmemchr and fflush leave the program's memory alone (#773, #759's
// cir2c-esbmc_algorithm_algorithm27 and busybox dirname-1).
#include <stdio.h>
#include <wchar.h>
extern void abort(void);
extern void __assert_fail(const char *, const char *, unsigned, const char *);
void reach_error() { __assert_fail("0", "model_unknown_calls.c", 3, "reach_error"); }
int main(void) {
  wchar_t a[4] = {10, 20, 30, 40};
  wchar_t *p = wmemchr(a, 20, 4);
  int r = fflush(NULL), q = fflush(stdout);
  if ((r != 0 && r != EOF) || (q != 0 && q != EOF))
    reach_error();
  if (a[0] != 10 || p != &a[1])
    reach_error();
  return 0;
}
