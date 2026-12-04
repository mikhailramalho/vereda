// RUN: -m32 --unwind 3
// RUN: -m64 --unwind 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument, which is declared to never be null
#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
extern int __VERIFIER_nondet_int(void);
static void done(void) {}
int main(void) {
  FILE *f = __VERIFIER_nondet_int() ? stdin : NULL;
  char *line = NULL; size_t n = 0;
  getdelim(&line, &n, '\n', f);
  return 0;
}
