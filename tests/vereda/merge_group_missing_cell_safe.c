// A three-way join where each arm writes a different heap byte: the arm for
// x == 0 leaves *q unwritten, so *q keeps its old byte, not the byte the
// first arm stored.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
int main(void) {
  unsigned char *p = malloc(1), *q = malloc(1), *r = malloc(1);
  __VERIFIER_assume(p && q && r);
  unsigned char op = *p, oq = *q, or = *r;
  int x = __VERIFIER_nondet_int();
  switch (x) {
  case 0: *p = op + 1; break;
  case 1: *q = oq + 1; break;
  default: *r = or + 1; break;
  }
  if (x == 0 && *q != oq)
    __VERIFIER_error();
  free(p);
  free(q);
  free(r);
  return 0;
}
