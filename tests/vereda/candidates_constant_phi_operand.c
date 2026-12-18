// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The induction step's global cell candidates follow a header phi's
// operands, here the constant 0 of i = 0. A constant has no use list, and
// asking for its users failed an assertion.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }
#define N 10000
struct S {
  int t;
  int *p;
};
struct S *a[N];
int main(void) {
  int i;
  for (i = 0; i < N; i = i + 2) {
    struct S *s = malloc(sizeof *s);
    if (!s)
      abort();
    s->t = __VERIFIER_nondet_int();
    if (s->t == 10)
      s->p = malloc(sizeof(int));
    a[i] = s;
  }
  for (i = 0; i < N; i = i + 2)
    if (a[i]->t == 10 && a[i]->t != 10)
      reach_error();
  return 0;
}
