// RUN: --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Strings that end in their object, and a precision that stops the read
// before the end of an object with no zero byte (C17 7.21.6.1p8).
#include <stdio.h>
#include <stdlib.h>
extern char __VERIFIER_nondet_char(void);

int main(void) {
  char s[2] = {'a', 'b'}, t[3] = {'a', 'b', 0};
  char u[4] = {__VERIFIER_nondet_char(), __VERIFIER_nondet_char(), __VERIFIER_nondet_char(), 0};
  printf("%s %.2s %.*s %.1s\n", t, s, 2, s, s + 1);
  printf("%s|%5s|%.9s\n", u, u + 3, u);
  puts(t);
  fputs(u, stdout);
  perror(t + 2);
  perror(NULL);
  char *h = malloc(2);
  if (!h)
    return 0;
  h[0] = __VERIFIER_nondet_char();
  h[1] = 0;
  printf("%s\n", h);
  puts(h);
  free(h);
  return 0;
}
