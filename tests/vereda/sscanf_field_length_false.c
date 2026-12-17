// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp -DSET
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp -DSET
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp -DLITERAL
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp -DLITERAL
// EXPECT: ^FALSE_DEREF$
#include <stdio.h>
extern void __VERIFIER_nondet_memory(void *, __SIZE_TYPE__);
int main(void) {
  char word[6];
#ifdef LITERAL
  sscanf("toolongword", "%s", word);
#else
  char src[48];
  __VERIFIER_nondet_memory(src, sizeof src);
  src[47] = 0;
#ifdef SET
  // Five matching bytes fit at this offset, but the zero does not.
  sscanf(src, "%[a-z]", word + 1);
#else
  sscanf(src, "%s", word);
#endif
#endif
  return 0;
}
