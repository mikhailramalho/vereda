// RUN: -m32 --unwind 3 --no-unwinding-assertions
// RUN: -m64 --unwind 3 --no-unwinding-assertions
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument, which is declared to never be null
#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
extern int __VERIFIER_nondet_int(void);
static void done(void) {}
int main(void) {
  const char *dir = __VERIFIER_nondet_int() ? "." : NULL;
  struct dirent **list;
  scandir(dir, &list, NULL, NULL);
  return 0;
}
