// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: array bounds violated
// Re-read a candidate terminator after a symbolic store can overwrite it.
#include <stdio.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char buf[8];
  memset(buf, 'x', sizeof buf);
  buf[1] = 0;
  buf[__VERIFIER_nondet_uint() & 7] = 'x';
  printf("%s", buf);
}
