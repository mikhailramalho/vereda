// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: \[\w+\.array-bounds-violated\.\d+\]
// mkstemp reads the template as a string, like glibc's strlen, so one
// without a terminator is read past its end (ASan does not see the read
// inside glibc; a template that ends at a guard page faults natively).
#include <stdlib.h>
#include <unistd.h>

int main(void) {
  char t[6] = {'X', 'X', 'X', 'X', 'X', 'X'};
  int fd = mkstemp(t);
  if (fd >= 0)
    close(fd);
  return 0;
}
