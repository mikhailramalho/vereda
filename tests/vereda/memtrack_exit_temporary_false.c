// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack at exit (#764), as memsafety/global-atexit-2: the pointer
// f stored into *g stays in f's frame only as a temporary f no longer uses,
// so once the handler frees g nothing holds *g.
#include <stdlib.h>
extern _Bool __VERIFIER_nondet_bool(void);
int **g;
void free_g(void) {
  free(g);
  g = 0;
}
void f(void) {
  *g = malloc(sizeof(int));
  if (__VERIFIER_nondet_bool())
    exit(1);
}
int main(void) {
  g = malloc(sizeof(int *));
  if (!g)
    return 0;
  atexit(free_g);
  f();
  free(*g);
  free(g);
  g = 0;
  return 0;
}
