// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// When mkstemp fails after checking the template, as for a directory that
// does not exist, glibc has already replaced the six X.
#include <stdlib.h>
#include <string.h>
extern void abort(void);
void reach_error(void) { abort(); }

int main(void) {
  char t[] = "/nonexistent-vereda/vrXXXXXX";
  if (mkstemp(t) < 0 && strcmp(t + 22, "XXXXXX"))
    reach_error();
  return 0;
}
