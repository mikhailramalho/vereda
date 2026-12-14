// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// deref_int_address_fail's shape with null, or an object's address, in
// place of the constant: the test skips null and the read stays in bounds.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct comp { int id; };
struct st { const struct comp *c; int meth; };
static const struct comp real = {1};
int main(void) {
  struct st *s = calloc(1, sizeof *s);
  if (!s)
    return 0;
  s->c = __VERIFIER_nondet_int() ? &real : (const struct comp *)0;
  if (__VERIFIER_nondet_int() && s->c != 0)
    s->meth = s->c->id;
  free(s);
  return 0;
}
