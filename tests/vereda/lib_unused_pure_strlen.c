// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: \[main\.null-pointer-dereference\.\d+\]  line 13  null pointer passed as argument
// As lib_unused_pure_call, for strlen, which glibc declares pure and
// nonnull: the unused call to the model stays, with its null check (#702).
#include <string.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char a[3] = {'a', 'b', 0};
  const char *s = __VERIFIER_nondet_int() ? a : 0;
  strlen(s);
  return 0;
}
