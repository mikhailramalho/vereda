// RUN: --unwind 4 -m32
// RUN: --unwind 4 -m64
// RUN: --unwind 4 -DCASE=1
// RUN: --unwind 4 -DCASE=2
// RUN: --unwind 4 -DCASE=3
// RUN: --unwind 4 -DCASE=4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
#include <stdio.h>
#include <wchar.h>
#ifndef CASE
#define CASE 0
#endif
int main(void) {
  char b[3] = {'a', 'b', 'c'};
  wchar_t w[3] = {L'a', L'b', L'c'};
  if (CASE == 0) printf("%s\n", b);
  if (CASE == 1) printf("%.*s", 4, b);
  if (CASE == 2) printf("%*.*ls", 5, 4, w);
  if (CASE == 3) printf("%.*s", -1, b);
  if (CASE == 4) fprintf(stderr, "%s", b);
}
