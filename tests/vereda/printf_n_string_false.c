// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=2
// EXPECT: ^VERIFICATION FAILED$
// The bound of printf_n_string_safe.c is reached; a string that does not
// end in its object fails the bounds check instead of being bounded.
#include <assert.h>
#include <stdio.h>
extern char __VERIFIER_nondet_char(void);

int main(void) {
  int n = 0;
  char s[8];
  for (int i = 0; i < 8; ++i)
    s[i] = __VERIFIER_nondet_char();
#if CASE == 1
  if (s[7])
    return 0;
  printf("%s%n", s, &n);
  assert(n < 7);
#else
  printf("%s%n", s, &n);
  assert(n <= 7);
#endif
  return 0;
}
