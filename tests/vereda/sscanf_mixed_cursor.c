// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The optional letter shifts the start of the first word. Both words,
// the sign and the base prefix share the same cursor across conversions.
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char src[80], first[3], last[3], ch;
  memset(src, ' ', sizeof src);
  int longer = __VERIFIER_nondet_int() != 0;
  src[34] = longer ? 'a' : ' ';
  memcpy(src + 35, "b -123 0x2A end", sizeof "b -123 0x2A end");
  int d = 0, x = 0, n = 0;
  int r = sscanf(src, "%s %3d%c %4i %2s%n", first, &d, &ch, &x, last, &n);
  assert(r == 5 && d == -12 && ch == '3' && x == 42 && n == 49);
  assert(first[0] == (longer ? 'a' : 'b') && first[longer] == 'b');
  assert(first[longer + 1] == 0 && last[0] == 'e' && last[1] == 'n' && last[2] == 0);
  d = 99;
  n = -1;
  r = sscanf(src, "%*s %1d%n", &d, &n);
  assert(r == 0 && d == 99 && n == -1);
  return 0;
}
