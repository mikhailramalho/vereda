// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int __VERIFIER_nondet_int(void);
char __VERIFIER_nondet_char(void);
int main(void) {
  char s[4];
  s[0] = __VERIFIER_nondet_char();
  s[1] = '5';
  s[2] = 0;
  s[3] = 0;
  int x = 42;
  char c = 'q';
  int r = sscanf(s, "%d%c", &x, &c);
  if (r == 0)
    assert(x == 42 && c == 'q');
  if (r >= 1)
    assert(x >= -9 && x <= 99);
  if (s[0] == 0)
    assert(r == -1);
  assert(r != 2);
  return 0;
}
