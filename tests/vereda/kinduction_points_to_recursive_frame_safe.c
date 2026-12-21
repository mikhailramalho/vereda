// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
// k-induction rejects recursion, so this stays UNKNOWN until it is admitted.
#include <stdlib.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
struct box { int *p; };
static struct box *B;
static void f(int depth) {
  int x = 0;
  if (depth) { B->p = &x; f(0); return; }
  while (__VERIFIER_nondet_int()) {
    *B->p = 1;
    if (*B->p == 3) { reach_error(); abort(); }
  }
}
int main(void) {
  B = malloc(sizeof *B);
  if (!B) return 0;
  f(1);
  free(B);
}
