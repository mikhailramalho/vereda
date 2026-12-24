// RUN: --unwind 2
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: a string read with no end
// A string whose only known zero byte is somewhere in an object of any
// size: whether it ends within the first bytes the walker reads is not
// known (#1504). A zero in the object's last byte would settle it
// (string_read_terminator.c).
#include <stdio.h>
#include <stdlib.h>
extern unsigned long __VERIFIER_nondet_ulong(void);

int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (!n)
    return 0;
  char *s = malloc(n);
  if (!s)
    return 0;
  s[__VERIFIER_nondet_ulong() % n] = 0;
  puts(s);
  free(s);
  return 0;
}
