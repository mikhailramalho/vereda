// RUN: -m32 -DKIND=0 --property=valid-memcleanup
// RUN: -m64 -DKIND=0 --property=valid-memcleanup
// RUN: -m32 -DKIND=1 --property=valid-memcleanup
// RUN: -m64 -DKIND=1 --property=valid-memcleanup
// EXPECT: ^VERIFICATION FAILED$
#include <err.h>
#include <stdlib.h>
static void *p;
int main(void) {
  p = malloc(4);
#if KIND == 0
  err(1, "bye");
#else
  errx(1, "bye");
#endif
}
