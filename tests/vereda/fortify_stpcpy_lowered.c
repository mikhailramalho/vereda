// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
extern char *stpcpy(char *, const char *);
extern char *__stpcpy_chk(char *, const char *, size_t);
extern char *__stpncpy_chk(char *, const char *, size_t, size_t);
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char d[5] = "xxxx", s[3] = {__VERIFIER_nondet_char(), 'b', 0};
  // LLVM can replace these checked calls with ordinary stpcpy/stpncpy.
  char *end = __stpcpy_chk(d, s, sizeof d);
  assert(end == d + (s[0] ? 2 : 0));
  assert(d[0] == s[0]);
  // A separate ordinary call must keep the model's returned end pointer
  // and copied bytes; the symbolic first character prevents constant folding.
  d[0] = d[1] = d[2] = d[3] = 'x';
  end = stpcpy(d, s);
  assert(end == d + (s[0] ? 2 : 0));
  assert(d[0] == s[0] && (s[0] ? d[1] == 'b' && d[2] == 0 : d[1] == 'x'));
  d[0] = d[1] = d[2] = d[3] = 'x';
  end = __stpncpy_chk(d, s, 3, sizeof d);
  assert(end == d + (s[0] ? 2 : 0));
  assert(d[0] == s[0] && d[2] == 0 && d[3] == 'x');
  assert(d[1] == (s[0] ? 'b' : 0));
}
