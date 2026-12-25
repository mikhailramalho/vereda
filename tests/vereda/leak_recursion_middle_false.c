// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// Only the middle one of three active calls has lost its block, and only on
// one path. The calls before and after it bind the same variable.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);

static void leave(void) { exit(0); }

static void down(int n, char *held) {
  char *p = malloc(4);
  if (n == 0)
    leave();
  if (n == 1 && __VERIFIER_nondet_int())
    p = held;
  down(n - 1, p);
  free(p);
}

int main(void) {
  down(2, NULL);
  return 0;
}
