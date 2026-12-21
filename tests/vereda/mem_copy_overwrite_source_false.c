// RUN: --property-file %S/properties/unreach-call.prp -m64
// EXPECT: ^VERIFICATION FAILED$
// Overwriting the source after a large copy into an unknown destination must
// not hide the copied pointer from reachability (#2284, #2300).
#include <stdlib.h>
#include <string.h>
void reach_error(void) { abort(); }
struct big {
  int *p;
  char pad[2040];
};
extern void ext(struct big *);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  struct big *a = malloc(sizeof *a), *b = malloc(sizeof *b), *c = malloc(sizeof *c);
  int *y = malloc(sizeof *y);
  if (!a || !b || !c || !y)
    return 0;
  *y = 0;
  a->p = y;
  struct big *d = __VERIFIER_nondet_int() ? b : c;
  memcpy(d, a, 1500);
  a->p = 0;
  ext(c);
  if (*y != 0)
    reach_error();
  return 0;
}
