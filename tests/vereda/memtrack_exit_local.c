// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack at exit (#764): a source variable still in scope holds an
// object, as ESBMC counts its locals, though the code never reads it again
// (the other path aborts, where valid-memtrack is not checked).
#include <stdlib.h>
extern _Bool __VERIFIER_nondet_bool(void);
void maybe_exit(void) {
  if (__VERIFIER_nondet_bool())
    exit(0);
}
int main(void) {
  int *p = malloc(sizeof(int));
  maybe_exit();
  abort();
}
