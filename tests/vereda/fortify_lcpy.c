// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <string.h>
#include <wchar.h>
extern size_t __strlcpy_chk(char *, const char *, size_t, size_t);
extern size_t __strlcat_chk(char *, const char *, size_t, size_t);
extern size_t __wcslcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern size_t __wcslcat_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern char __VERIFIER_nondet_char(void);
int main(void) {
  {
    char c = __VERIFIER_nondet_char();
    char s[4] = {c, 'b', 'c', 0};
    size_t len = c == 0 ? 0 : 3;
    char fit[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
    assert(__strlcpy_chk(fit, s, 6, 6) == len);
    assert(fit[0] == c);
    assert(fit[1] == (c == 0 ? 'x' : 'b'));
    assert(fit[2] == (c == 0 ? 'x' : 'c'));
    assert(fit[3] == (c == 0 ? 'x' : 0));
    assert(fit[4] == 'x');
    assert(fit[5] == 'x');
    char trunc[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
    assert(__strlcpy_chk(trunc, s, 3, 6) == len);
    assert(trunc[0] == c);
    assert(trunc[1] == (c == 0 ? 'x' : 'b'));
    assert(trunc[2] == (c == 0 ? 'x' : 0));
    assert(trunc[3] == 'x');
    assert(trunc[4] == 'x');
    assert(trunc[5] == 'x');
    char zero[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
    assert(__strlcpy_chk(zero, s, 0, 6) == len);
    assert(zero[0] == 'x');
    assert(zero[1] == 'x');
    assert(zero[2] == 'x');
    assert(zero[3] == 'x');
    assert(zero[4] == 'x');
    assert(zero[5] == 'x');
    char one[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
    assert(__strlcpy_chk(one, s, 1, 6) == len);
    assert(one[0] == 0);
    assert(one[1] == 'x');
    assert(one[2] == 'x');
    assert(one[3] == 'x');
    assert(one[4] == 'x');
    assert(one[5] == 'x');
  }
  {
    char c = __VERIFIER_nondet_char();
    char s[4] = {c, 'b', 'c', 0};
    size_t len = c == 0 ? 0 : 3;
    char fit[6] = {'a', 0, 'x', 'x', 'x', 'x'};
    assert(__strlcat_chk(fit, s, 6, 6) == 1 + len);
    assert(fit[0] == 'a');
    assert(fit[1] == c);
    assert(fit[2] == (c == 0 ? 'x' : 'b'));
    assert(fit[3] == (c == 0 ? 'x' : 'c'));
    assert(fit[4] == (c == 0 ? 'x' : 0));
    assert(fit[5] == 'x');
    char trunc[6] = {'a', 0, 'x', 'x', 'x', 'x'};
    assert(__strlcat_chk(trunc, s, 3, 6) == 1 + len);
    assert(trunc[0] == 'a');
    assert(trunc[1] == c);
    assert(trunc[2] == (c == 0 ? 'x' : 0));
    assert(trunc[3] == 'x');
    assert(trunc[4] == 'x');
    assert(trunc[5] == 'x');
    char zero[6] = {'a', 0, 'x', 'x', 'x', 'x'};
    assert(__strlcat_chk(zero, s, 0, 6) == len);
    assert(zero[0] == 'a');
    assert(zero[1] == 0);
    assert(zero[2] == 'x');
    assert(zero[3] == 'x');
    assert(zero[4] == 'x');
    assert(zero[5] == 'x');
    char one[6] = {'a', 0, 'x', 'x', 'x', 'x'};
    assert(__strlcat_chk(one, s, 1, 6) == 1 + len);
    assert(one[0] == 'a');
    assert(one[1] == 0);
    assert(one[2] == 'x');
    assert(one[3] == 'x');
    assert(one[4] == 'x');
    assert(one[5] == 'x');
    char full[3] = {'x', 'y', 'z'};
    assert(__strlcat_chk(full, s, 3, 6) == 3 + len);
    assert(full[0] == 'x' && full[1] == 'y' && full[2] == 'z');
  }
  {
    wchar_t c = __VERIFIER_nondet_char();
    wchar_t s[4] = {c, 'b', 'c', 0};
    size_t len = c == 0 ? 0 : 3;
    wchar_t fit[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
    assert(__wcslcpy_chk(fit, s, 6, 6) == len);
    assert(fit[0] == c);
    assert(fit[1] == (c == 0 ? 'x' : 'b'));
    assert(fit[2] == (c == 0 ? 'x' : 'c'));
    assert(fit[3] == (c == 0 ? 'x' : 0));
    assert(fit[4] == 'x');
    assert(fit[5] == 'x');
    wchar_t trunc[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
    assert(__wcslcpy_chk(trunc, s, 3, 6) == len);
    assert(trunc[0] == c);
    assert(trunc[1] == (c == 0 ? 'x' : 'b'));
    assert(trunc[2] == (c == 0 ? 'x' : 0));
    assert(trunc[3] == 'x');
    assert(trunc[4] == 'x');
    assert(trunc[5] == 'x');
    wchar_t zero[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
    assert(__wcslcpy_chk(zero, s, 0, 6) == len);
    assert(zero[0] == 'x');
    assert(zero[1] == 'x');
    assert(zero[2] == 'x');
    assert(zero[3] == 'x');
    assert(zero[4] == 'x');
    assert(zero[5] == 'x');
    wchar_t one[6] = {'x', 'x', 'x', 'x', 'x', 'x'};
    assert(__wcslcpy_chk(one, s, 1, 6) == len);
    assert(one[0] == 0);
    assert(one[1] == 'x');
    assert(one[2] == 'x');
    assert(one[3] == 'x');
    assert(one[4] == 'x');
    assert(one[5] == 'x');
  }
  {
    wchar_t c = __VERIFIER_nondet_char();
    wchar_t s[4] = {c, 'b', 'c', 0};
    size_t len = c == 0 ? 0 : 3;
    wchar_t fit[6] = {'a', 0, 'x', 'x', 'x', 'x'};
    assert(__wcslcat_chk(fit, s, 6, 6) == 1 + len);
    assert(fit[0] == 'a');
    assert(fit[1] == c);
    assert(fit[2] == (c == 0 ? 'x' : 'b'));
    assert(fit[3] == (c == 0 ? 'x' : 'c'));
    assert(fit[4] == (c == 0 ? 'x' : 0));
    assert(fit[5] == 'x');
    wchar_t trunc[6] = {'a', 0, 'x', 'x', 'x', 'x'};
    assert(__wcslcat_chk(trunc, s, 3, 6) == 1 + len);
    assert(trunc[0] == 'a');
    assert(trunc[1] == c);
    assert(trunc[2] == (c == 0 ? 'x' : 0));
    assert(trunc[3] == 'x');
    assert(trunc[4] == 'x');
    assert(trunc[5] == 'x');
    wchar_t zero[6] = {'a', 0, 'x', 'x', 'x', 'x'};
    assert(__wcslcat_chk(zero, s, 0, 6) == len);
    assert(zero[0] == 'a');
    assert(zero[1] == 0);
    assert(zero[2] == 'x');
    assert(zero[3] == 'x');
    assert(zero[4] == 'x');
    assert(zero[5] == 'x');
    wchar_t one[6] = {'a', 0, 'x', 'x', 'x', 'x'};
    assert(__wcslcat_chk(one, s, 1, 6) == 1 + len);
    assert(one[0] == 'a');
    assert(one[1] == 0);
    assert(one[2] == 'x');
    assert(one[3] == 'x');
    assert(one[4] == 'x');
    assert(one[5] == 'x');
    wchar_t full[3] = {'x', 'y', 'z'};
    assert(__wcslcat_chk(full, s, 3, 6) == 3 + len);
    assert(full[0] == 'x' && full[1] == 'y' && full[2] == 'z');
  }
}
