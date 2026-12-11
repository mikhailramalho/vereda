// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// In the C locale glibc's %m writes strerror(errno) untranslated: at most
// 49 bytes ("Invalid or incomplete multibyte or wide character"), and 25
// for an unknown number (#1390).
#include <assert.h>
#include <errno.h>
#include <locale.h>
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int n = 0;
  errno = __VERIFIER_nondet_int();
  printf("%m%n", &n);
  assert(n >= 0 && n <= 49);
  n = 0;
  printf("%.3m|%5m%n", &n);
  assert(n >= 0 && n <= 3 + 1 + 49);
  setlocale(LC_MESSAGES, "C");
  n = 0;
  printf("%m%n", &n);
  assert(n >= 0 && n <= 49);
  return 0;
}
