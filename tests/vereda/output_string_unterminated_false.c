// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// RUN: --unwind 2 -DCASE=4
// RUN: --unwind 2 -DCASE=5
// RUN: --unwind 2 -DCASE=6
// RUN: --unwind 2 -DCASE=7
// RUN: --unwind 2 -DCASE=8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure
// An output call reads a string through its end, so one with no zero byte
// in its object is read past it (#1419).
#include <stdio.h>
#include <stdlib.h>
extern char __VERIFIER_nondet_char(void);

int main(void) {
  char s[2] = {'a', 'b'}, t[3] = {'a', 'b', 'c'};
#if CASE == 1
  printf("%s\n", s);
#elif CASE == 2
  // The precision is past the end of the object.
  printf("%.5s\n", t);
#elif CASE == 3
  puts(s);
#elif CASE == 4
  fputs(s, stdout);
#elif CASE == 5
  char *h = malloc(2);
  if (!h)
    return 0;
  h[0] = 'a';
  h[1] = 'b';
  printf("%d %s\n", 1, h);
  free(h);
#elif CASE == 6
  // The last byte may be zero, and may not.
  t[2] = __VERIFIER_nondet_char();
  fprintf(stderr, "%s", t);
#elif CASE == 7
  perror(s);
#else
  printf("%s", t + 1);
#endif
  return 0;
}
