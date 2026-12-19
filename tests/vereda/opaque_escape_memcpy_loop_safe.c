// RUN: -m64 -DN=16 --property-file %S/properties/unreach-call.prp --unwind 21 --no-unwinding-assertions
// RUN: -m64 -DN=20 --property-file %S/properties/unreach-call.prp --unwind 21 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
#include <string.h>

extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
// An unconstrained indirect call models an opaque function without an undefined helper.
#define opaque(p) ((void (*)(void *))__VERIFIER_nondet_ulong())(p)

struct dev { int f; };
struct box { struct dev *p[8]; };

int main(void) {
  struct dev *d = malloc(sizeof *d);
  if (!d) return 0;
  d->f = 0;
  struct box a, b;
  for (int i = 0; i < 8; i++) { a.p[i] = 0; b.p[i] = 0; }
  int flag = __VERIFIER_nondet_int();
  if (flag) { a.p[3] = d; a.p[5] = d; }
  int e = 0;
  for (int k = 0; k < N; k++) {
    if (__VERIFIER_nondet_int()) memcpy(&b, &a, sizeof a);
    else memcpy(&a, &b, sizeof a);
    if (!flag && !e) { opaque(&b); e = 1; }
    d->f = 0;
    opaque(0);
  }
  if (e && d->f != 0) reach_error();
  return 0;
}
