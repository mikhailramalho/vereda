// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <string.h>
#include <wchar.h>
extern size_t strlcat(char *, const char *, size_t);
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char c = __VERIFIER_nondet_char();
  char s[4] = {c, 'b', 'c', 0};
  size_t len = c == 0 ? 0 : 3;
  char fit[6] = {'a', 0, 'x', 'x', 'x', 'x'};
  assert(strlcat(fit, s, 6) == 1 + len);
  assert(fit[0] == 'a');
  assert(fit[1] == c);
  assert(fit[2] == (c == 0 ? 'x' : 'b'));
  assert(fit[3] == (c == 0 ? 'x' : 'c'));
  assert(fit[4] == (c == 0 ? 'x' : 0));
  assert(fit[5] == 'x');
  char trunc[6] = {'a', 0, 'x', 'x', 'x', 'x'};
  assert(strlcat(trunc, s, 3) == 1 + len);
  assert(trunc[0] == 'a');
  assert(trunc[1] == c);
  assert(trunc[2] == (c == 0 ? 'x' : 0));
  assert(trunc[3] == 'x');
  assert(trunc[4] == 'x');
  assert(trunc[5] == 'x');
  char zero[6] = {'a', 0, 'x', 'x', 'x', 'x'};
  assert(strlcat(zero, s, 0) == len);
  assert(zero[0] == 'a');
  assert(zero[1] == 0);
  assert(zero[2] == 'x');
  assert(zero[3] == 'x');
  assert(zero[4] == 'x');
  assert(zero[5] == 'x');
  char one[6] = {'a', 0, 'x', 'x', 'x', 'x'};
  assert(strlcat(one, s, 1) == 1 + len);
  assert(one[0] == 'a');
  assert(one[1] == 0);
  assert(one[2] == 'x');
  assert(one[3] == 'x');
  assert(one[4] == 'x');
  assert(one[5] == 'x');
  char full[3] = {'x', 'y', 'z'};
  assert(strlcat(full, s, 3) == 3 + len);
  assert(full[0] == 'x' && full[1] == 'y' && full[2] == 'z');
}
