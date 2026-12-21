// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// expect FAILED: copy into one of two buffers chosen nondeterministically
#include <stdlib.h>
#include <string.h>
void reach_error(void) { abort(); }
extern int __VERIFIER_nondet_int(void);
struct big { int *p; char pad[4096]; };
extern unsigned long __VERIFIER_nondet_ulong(void);
#define ext(p) ((void (*)(struct big *))__VERIFIER_nondet_ulong())(p)
int main(void) {
  struct big *a = malloc(sizeof *a), *b = malloc(sizeof *b), *c = malloc(sizeof *c);
  int *y = malloc(sizeof *y);
  if (!a || !b || !c || !y) return 0;
  *y = 0;
  a->p = y;
  struct big *d = __VERIFIER_nondet_int() ? b : c;
  memcpy(d, a, 1500);
  a->p = 0;
  ext(c);
  if (*y != 0) reach_error();
  return 0;
}
