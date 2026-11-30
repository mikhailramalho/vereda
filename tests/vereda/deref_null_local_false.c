// RUN: --unwind 2
// RUN: -m32 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.null-pointer-dereference\.1\] +line 13 +dereference failure: NULL pointer
// The check of an access through a pointer kept in a local tests the base
// it was made from: &p->arr[k] is not null even where p is.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
struct s { unsigned a, arr[4]; };
int main(void) {
  struct s *p = malloc(sizeof *p);
  unsigned *q = &p->arr[__VERIFIER_nondet_uint() & 3];
  *q = 1;
  return 0;
}
