// puts reads its string, so a freed one fails at the call, as a read of it
// would.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 17  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  char *p = malloc(4);
  if (!p)
    return 0;
  p[0] = 'h';
  p[1] = 0;
  free(p);
  puts(p);
  return 0;
}
