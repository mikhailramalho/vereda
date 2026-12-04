// EXPECT: ^VERIFICATION SUCCESSFUL$
// A copy of many lengths into a calloc'd object that may be null writes both
// the object's own arrays and the shared ones: each keeps its own bytes, so
// the source still reads what was stored in it and the copy matches it.
#include <stdlib.h>
#include <string.h>
extern char __VERIFIER_nondet_char(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char s[4] = {__VERIFIER_nondet_char(), 'b', 'c', 0};
  unsigned long n = __VERIFIER_nondet_ulong();
  if (n < 1 || n > 4)
    return 0;
  char *d = calloc(n, 1);
  if (!d)
    return 0;
  memcpy(d, s, n);
  __VERIFIER_assert(d[0] == s[0]);
  free(d);
  return 0;
}
