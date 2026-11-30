// A library model reading a freed string fails: strlen's reads check the
// string as the program's do, reported at the program's call.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 17  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>

int main(void) {
  char *s = malloc(4);
  if (!s)
    return 0;
  s[0] = 'a';
  s[1] = 0;
  free(s);
  return strlen(s);
}
