// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
// A constant address no object holds, kept in a heap object and read back,
// is not null, so the test passes and the read goes to address 8 (the
// openssl s3_clnt tasks' new_compression; ASan: SEGV on address 0x8).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct comp { int id; };
struct st { const struct comp *c; int meth; };
int main(void) {
  struct st *s = calloc(1, sizeof *s);
  if (!s)
    return 0;
  s->c = (const struct comp *)8;
  if (__VERIFIER_nondet_int() && s->c != 0)
    s->meth = s->c->id;
  free(s);
  return 0;
}
