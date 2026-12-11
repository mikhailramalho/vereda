// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.invalidated-dynamic-object\.1\]
// printf's %s reads its string's first byte, here in a freed object (#1466).
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  char *p = malloc(2);
  if (!p)
    return 0;
  p[0] = 0;
  free(p);
  printf("%s", p);
  return 0;
}
