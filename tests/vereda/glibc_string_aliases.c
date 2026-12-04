// RUN: --unwind 12 --force-malloc-success
// RUN: --unwind 12 --force-malloc-success -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdlib.h>
extern char *__strdup(const char *);
extern unsigned long __strtoul_internal(const char *, char **, int, int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int digit = __VERIFIER_nondet_int();
  __VERIFIER_assume(digit >= 0 && digit <= 9);
  char s[] = "  +0x00z";
  s[6] = '0' + digit;
  char *d = __strdup(s);
  assert(d != s && d[6] == s[6] && d[7] == 'z' && d[8] == 0);
  d[0] = 'x';
  assert(s[0] == ' ');
  free(d);
  char *end;
  assert(__strtoul_internal(s, &end, 0, 0) == (unsigned long)digit);
  assert(end == s + 7);
  assert(__strtoul_internal(s, &end, 0, 1) == (unsigned long)digit);
  assert(end == s + 7);
  char grouped[] = "1,234";
  assert(__strtoul_internal(grouped, &end, 10, 1) == 1);
  assert(end == grouped + 1);
}
