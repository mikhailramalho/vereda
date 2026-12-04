// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// argv lives for the whole program, as a global: a block it points to at
// exit is still tracked (LeakSanitizer reports no leak either), though not
// cleaned up.
#include <stdlib.h>
int main(int argc, char **argv) {
  if (argc > 1)
    argv[1] = malloc(4);
  return 0;
}
