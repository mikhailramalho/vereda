// RUN: -m64 --multi-property --unwind 3 --no-unwinding-assertions
// RUN: -m32 --multi-property --unwind 3 --no-unwinding-assertions
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: line 14  dereference failure: invalidated dynamic object
// EXPECT: line 15  dereference failure: invalidated dynamic object
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char *p = malloc(2);
  if (!p) return 0;
  p[0] = '1'; p[1] = 0;
  free(p);
  if (__VERIFIER_nondet_int()) atoi(p);
  else strlen(p);
  return 0;
}
