// RUN: -m32 --unwind 5
// RUN: -m64 --unwind 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
// The last byte of a wide character is zero without ending the string.
#include <stdio.h>
#include <wchar.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  wchar_t s[4] = {L'a', L'b', L'c', L'd'};
  printf("%ls\n", s + __VERIFIER_nondet_uint() % 4);
}
