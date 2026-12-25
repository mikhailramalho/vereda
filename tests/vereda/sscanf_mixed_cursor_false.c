// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated by scanf length
// The width-limited integer leaves a digit for the next string field.
// Only one input branch leaves room for its terminator.
#include <stdio.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char src[64], word[2];
  memset(src, ' ', sizeof src);
  memcpy(src + 40, "123x", sizeof "123x");
  if (__VERIFIER_nondet_int())
    src[43] = ' ';
  sscanf(src, "%*2d%s", word);
  return 0;
}
