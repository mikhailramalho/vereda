// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A failed numeric conversion cannot restart on a later digit or assign
// the subsequent string. A successful one must stop exactly at the comma.
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char src[96], tag[3] = "no";
  memset(src, ' ', sizeof src);
  int good = __VERIFIER_nondet_int() != 0;
  src[40] = good ? '1' : 'x';
  memcpy(src + 41, "7,ok", sizeof "7,ok");
  int d = 91, n = -1;
  int r = sscanf(src, "%d,%[a-z]%n", &d, tag, &n);
  if (good) {
    assert(r == 2 && d == 17 && n == 45);
    assert(tag[0] == 'o' && tag[1] == 'k' && tag[2] == 0);
  } else {
    assert(r == 0 && d == 91 && n == -1);
    assert(tag[0] == 'n' && tag[1] == 'o' && tag[2] == 0);
  }
  return 0;
}
