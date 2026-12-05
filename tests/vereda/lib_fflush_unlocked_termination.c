// The model's effect primitive does not call an address-taken function.
// RUN: --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
#define _GNU_SOURCE
#include <stdio.h>
static void callback(void) {}
int main(void) {
  void (*volatile p)(void) = callback;
  (void)p;
  fflush_unlocked(stdout);
}
