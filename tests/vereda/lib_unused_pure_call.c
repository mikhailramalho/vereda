// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: \[main\.null-pointer-dereference\.1\]  line 13  dereference
// glibc declares atoi pure, so the program's declaration says it only reads
// memory; InstCombine must still not delete the unused call before the model,
// which reads the maybe-null string, is linked (#702).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  const char *s = __VERIFIER_nondet_int() ? "12" : 0;
  atoi(s);
  return 0;
}
