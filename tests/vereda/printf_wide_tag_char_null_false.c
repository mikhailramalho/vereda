// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: NULL pointer
#include <stdio.h>
#include <wchar.h>
int main(void) {
  // glibc writes nothing for a Unicode tag character and goes on to %n.
  printf("%lc%n", (wint_t)0xE0041, (int *)0);
}
