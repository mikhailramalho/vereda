// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <string.h>
#include <wchar.h>
extern size_t wcslcpy(wchar_t *, const wchar_t *, size_t);
extern char __VERIFIER_nondet_char(void);
int main(void) {
  wchar_t c = __VERIFIER_nondet_char();
  wchar_t s[4] = {c, 'b', 'c', 0};
  size_t len = c == 0 ? 0 : 3;
  wchar_t fit[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
  assert(wcslcpy(fit, s, 6) == len);
  assert(fit[0] == c);
  assert(fit[1] == (c == 0 ? 'x' : 'b'));
  assert(fit[2] == (c == 0 ? 'x' : 'c'));
  assert(fit[3] == (c == 0 ? 'x' : 0));
  assert(fit[4] == 'x');
  assert(fit[5] == 'x');
  wchar_t trunc[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
  assert(wcslcpy(trunc, s, 3) == len);
  assert(trunc[0] == c);
  assert(trunc[1] == (c == 0 ? 'x' : 'b'));
  assert(trunc[2] == (c == 0 ? 'x' : 0));
  assert(trunc[3] == 'x');
  assert(trunc[4] == 'x');
  assert(trunc[5] == 'x');
  wchar_t zero[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
  assert(wcslcpy(zero, s, 0) == len);
  assert(zero[0] == 'x');
  assert(zero[1] == 'x');
  assert(zero[2] == 'x');
  assert(zero[3] == 'x');
  assert(zero[4] == 'x');
  assert(zero[5] == 'x');
  wchar_t one[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
  assert(wcslcpy(one, s, 1) == len);
  assert(one[0] == 0);
  assert(one[1] == 'x');
  assert(one[2] == 'x');
  assert(one[3] == 'x');
  assert(one[4] == 'x');
  assert(one[5] == 'x');
}
