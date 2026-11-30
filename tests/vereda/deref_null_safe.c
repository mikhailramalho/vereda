// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED +\[\w+\.null-pointer-dereference
// Accesses through pointers that are never null pass: a checked malloc, a
// pointer chosen among objects, a parameter, an array and a struct field.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct s { int a, b; };
static int get(struct s *q) { return q->b; }
int main(void) {
  int *m = malloc(2 * sizeof(int));
  if (!m)
    return 1;
  m[0] = 1;
  m[1] = m[0] + 1;
  struct s v = {1, 2}, w = {3, 4};
  struct s *p = __VERIFIER_nondet_int() ? &v : &w;
  int a[3] = {5, 6, 7};
  int *q = a + (__VERIFIER_nondet_int() & 1);
  int r = get(p) + q[1] + m[1];
  free(m);
  return r;
}
