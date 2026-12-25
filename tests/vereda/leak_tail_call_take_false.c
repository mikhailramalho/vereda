// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// As leak_tail_call_take_safe.c, but the last call drops the block.
#include <stdlib.h>
static void take(char **from, char *held, int n) {
  if (n == 0) {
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
