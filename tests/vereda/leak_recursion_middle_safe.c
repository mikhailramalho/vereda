// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As leak_recursion_middle_false.c, but the middle call frees the block first.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);

static void leave(void) { exit(0); }

static void down(int n, char *held) {
  char *p = malloc(4);
  if (n == 0)
    leave();
  if (n == 1 && __VERIFIER_nondet_int()) {
    free(p);
    p = held;
  }
  down(n - 1, p);
  free(p);
}

int main(void) {
  down(2, NULL);
  return 0;
}
