// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// Unused calls to pure library functions kept for their checks (#702) pass
// when every argument is a valid string.
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  const char *s = __VERIFIER_nondet_int() ? "12" : "x";
  atoi(s);
  strlen(s);
  strcmp(s, "12");
  return 0;
}
