// RUN: --unwind 4 --force-malloc-success
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: invalidated dynamic object
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  char *p = malloc(3);
  p[0] = 'a'; p[1] = 0;
  free(p);
  printf("%2s", p);
}
