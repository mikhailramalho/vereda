// RUN: -m32 --unwind 5
// RUN: -m64 --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A wide string ends at a zero character, from any offset before it.
#include <stdio.h>
#include <wchar.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  wchar_t s[4] = {L'a', L'b', L'c', 0};
  printf("%ls\n", s + __VERIFIER_nondet_uint() % 4);
}
