// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// A zero preceding the selected suffix does not terminate that suffix.
#include <stdio.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char text[3] = {'a', 0, 'b'}, word[4];
  unsigned start = __VERIFIER_nondet_uint() & 2;
  sscanf(text + start, "%s", word);
  return 0;
}
