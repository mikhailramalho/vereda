// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Only the calls hold the block while they wait, and the last puts it back.
#include <stdlib.h>
static void take(char **from, char *held, int n) {
  if (n == 0) {
    *from = held;
    return;
  }
  char *p = *from;
  *from = NULL;
  take(from, p ? p : held, n - 1);
}
int main(void) {
  char *block = malloc(4);
  take(&block, NULL, 2);
  free(block);
  return 0;
}
