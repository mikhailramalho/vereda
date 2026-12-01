// puts and fputs of live strings pass: a literal, a heap string, a local,
// and through printLine's printf("%s\n"); each returns a nonnegative value
// or EOF, as C17 7.21.7.9 and 7.21.7.4 say.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED
#include <stdio.h>
#include <stdlib.h>

extern void __VERIFIER_assert(int);

static void printLine(const char *line) {
  if (line != NULL)
    printf("%s\n", line);
}

int main(void) {
  char local[3] = "ok";
  char *p = malloc(3);
  if (!p)
    return 0;
  p[0] = 'h';
  p[1] = 'i';
  p[2] = 0;
  int a = puts("literal"), b = puts(p), c = puts(local);
  __VERIFIER_assert((a >= 0 || a == EOF) && (b >= 0 || b == EOF) && (c >= 0 || c == EOF));
  int d = fputs(p, stdout);
  __VERIFIER_assert(d >= 0 || d == EOF);
  printLine(p);
  printLine(NULL);
  free(p);
  return 0;
}
