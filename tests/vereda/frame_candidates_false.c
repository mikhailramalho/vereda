// RUN: -m64 --property unreach-call
// RUN: -m32 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// The source may be the destination itself, one byte behind: each copied
// byte is the one the previous iteration wrote, so 'x' reaches d[2].
#include <stdlib.h>
extern void __VERIFIER_assume(int);
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern char __VERIFIER_nondet_char(void);
extern void reach_error(void);
char *keep;
int main(void) {
  char *s = malloc(11);
  if (!s)
    return 0;
  for (int j = 0; j < 10; ++j)
    s[j] = __VERIFIER_nondet_char();
  s[10] = 0;
  char *d = malloc(12);
  if (!d)
    return 0;
  keep = d;
  d[0] = 'x';
  char *p = __VERIFIER_nondet_int() ? s : d;
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 2 && n <= 10);
  for (unsigned i = 0; i < n; ++i)
    d[i + 1] = p[i];
  if (p == d && d[2] == 'x')
    reach_error();
  free(s);
  free(d);
  return 0;
}
