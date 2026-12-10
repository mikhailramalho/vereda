// A precision covering an array needs no terminator; a zero precision reads nothing.
// RUN: --unwind 4 -m32
// RUN: --unwind 4 -m64
// RUN: --unwind 4 --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  char b[3] = {'a', 'b', 'c'};
  wchar_t w[3] = {L'a', L'b', L'c'};
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 0 && n <= 3);
  int counts[2] = {7, 9};
  printf("%*.*s%n", 2, n, b, &counts[0]);
  printf("%.*ls", n, w);
  printf("%.0s", (char *)0);
  char *p = malloc(1);
  if (p) { free(p); printf("%.*s", 0, p); }
  printf("%.3s", b);
  printf("%s", "abc");
  char *q = malloc(4);
  if (q) { q[0] = 'x'; q[1] = 'y'; q[2] = 0; q[3] = 0; }
  char *tail = q ? q + 1 : 0;
  if (tail) printf("%s", tail);
  free(q);
  // C-locale conversion fails, but glibc's wcsrtombs scans for the
  // terminator (wcsnlen) before converting.
  wchar_t unencodable[2] = {0x100, 0};
  printf("%ls", unencodable);
  __VERIFIER_assert(counts[1] == 9);
}
