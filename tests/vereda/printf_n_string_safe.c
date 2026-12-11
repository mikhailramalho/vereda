// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A %s string whose end is not a byte known to be zero is still checked
// to end inside its object, so the count is at most the bytes left in it
// before the last (#1390).
#include <assert.h>
#include <stdio.h>
extern char __VERIFIER_nondet_char(void);

int main(void) {
  int n = 0;
  char s[8];
  for (int i = 0; i < 8; ++i)
    s[i] = __VERIFIER_nondet_char();
  if (s[7])
    return 0;
  printf("%s%n", s, &n);
  assert(n >= 0 && n <= 7);
  n = 0;
  printf("%s|%s%n", s + 2, s, &n);
  assert(n >= 0 && n <= 5 + 1 + 7);
  return 0;
}
