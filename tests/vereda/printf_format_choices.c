// A format buffer whose bytes are choices. Each choice used to fork the
// format decoder, recursively and without limit: 2^20 formats here, and a
// stack overflow on the coreutils tasks. Past a fixed number of forks the
// format stays unresolved, as an opaque call.
// RUN: --unwind 21
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
static char a[4000], b[4000];
int main(void) {
  memset(a, 'a', sizeof a - 1);
  memset(b, 'b', sizeof b - 1);
  char *f = __VERIFIER_nondet_int() ? a : b;
  for (int i = 0; i < 20; ++i)
    if (__VERIFIER_nondet_int())
      f[i] = 'x';
  printf(f);
  return 0;
}
