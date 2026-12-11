// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: \[\w+\.array-bounds-violated\.\d+\]
// A name that does not fit fails with ENAMETOOLONG and is left without its
// end, so puts reads past the buffer.
#include <stdio.h>
#include <unistd.h>

int main(void) {
  char h[1];
  gethostname(h, sizeof h);
  puts(h);
  return 0;
}
