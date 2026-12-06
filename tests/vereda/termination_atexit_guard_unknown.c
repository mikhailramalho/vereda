// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// exit runs the handler, which never returns: an odd n does not terminate.
// The exit branch must give no assumption (#361); the call to atexit already
// stops the proof, as a bodyless function may call the handler.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
static void forever(void) {
  for (;;)
    ;
}

int main(void) {
  atexit(forever);
  unsigned n = __VERIFIER_nondet_int();
  if (n % 2)
    exit(0);
  for (unsigned i = 0; i != n; i += 2)
    ;
  return 0;
}
