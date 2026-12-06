// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT-NOT: ^TRUE$
// abort raises SIGABRT, whose handler never returns: an odd n does not
// terminate. The abort branch must give no assumption (#361); the call to
// signal already stops the proof, as a bodyless function may call the handler.
#include <signal.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
static void forever(int sig) {
  for (;;)
    ;
}

int main(void) {
  signal(SIGABRT, forever);
  unsigned n = __VERIFIER_nondet_int();
  if (n % 2)
    abort();
  for (unsigned i = 0; i != n; i += 2)
    ;
  return 0;
}
