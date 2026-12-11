// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// RUN: --unwind 2 -DCASE=4
// RUN: --unwind 2 -DCASE=5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// string_read_after_free_false.c with a string that ends in its object.
#include <stdio.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char s[2] = {'#', 0};
#if CASE == 1
  char *p = malloc(1);
  free(p);
#elif CASE == 2
  // Static, so that the object left live is not a leak natively.
  static char *p;
  p = malloc(1);
  if (__VERIFIER_nondet_int())
    free(p);
#elif CASE == 3
  free(NULL);
#elif CASE == 4
  char *p = __VERIFIER_nondet_int() ? malloc(1) : malloc(2);
  free(p);
#else
  char *p = malloc(1);
  free(p);
  printf("%s", s);
  return 0;
#endif
  puts(s);
  return 0;
}
