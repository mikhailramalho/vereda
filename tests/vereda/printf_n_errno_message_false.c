// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=2
// EXPECT: ^VERIFICATION FAILED$
// The bound of printf_n_errno_message_safe.c is reached (EILSEQ), and
// none holds once the messages locale may be another.
#include <assert.h>
#include <errno.h>
#include <locale.h>
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int n = 0;
  errno = __VERIFIER_nondet_int();
#if CASE == 1
  printf("%m%n", &n);
  assert(n < 49);
#else
  setlocale(LC_MESSAGES, "");
  printf("%m%n", &n);
  assert(n <= 49);
#endif
  return 0;
}
