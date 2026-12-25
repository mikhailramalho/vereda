// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// As leak_tail_call_callee_safe.c, but each call clears p first.
#include <stdlib.h>
static void stop(int n) {
  if (n == 0)
    exit(0);
}
static void down(int n) {
  char *p = malloc(4);
  stop(n);
  p = NULL;
  down(n - 1);
}
int main(void) {
  down(2);
  return 0;
}
