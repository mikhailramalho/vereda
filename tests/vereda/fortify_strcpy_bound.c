// RUN: -m64 --max-k-step 2 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --max-k-step 2 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// __strcpy_chk knows the length before it copies, so it copies with one
// memcpy: a second loop over the characters took the bound to the length.
#include <string.h>
extern char __VERIFIER_nondet_char(void);
extern void reach_error(void);
char *__strcpy_chk(char *, const char *, size_t);

int main(void) {
  char a[12], d[12];
  for (int i = 0; i < 11; i++)
    a[i] = __VERIFIER_nondet_char();
  a[11] = 0;
  if (__strcpy_chk(d, a, sizeof d) != d)
    reach_error();
  if (strlen(d) != strlen(a) || d[0] != a[0] || d[strlen(a)])
    reach_error();
  return 0;
}
