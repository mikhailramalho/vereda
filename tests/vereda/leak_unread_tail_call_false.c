// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// As leak_unread_tail_call_safe.c, but each call clears p first.
#include <stdlib.h>
static void down(int n) {
  char *p = malloc(4);
  if (n == 0)
    exit(0);
  p = NULL;
  down(n - 1);
}
int main(void) {
  down(2);
  return 0;
}
