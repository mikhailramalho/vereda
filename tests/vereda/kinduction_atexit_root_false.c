// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The helper's local p must stop being a leak root when its call returns.
// On h's exit, free_g1 clears g before free_g2 can free the inner allocation.
#include <stdlib.h>
extern _Bool __VERIFIER_nondet_bool(void);
static int **g;
static void *safe_malloc_or_loop(size_t size) {
  void *p = malloc(size);
  if (!p)
    while (1) { }
  return p;
}
static void free_g1(void) {
  free(g);
  g = NULL;
}
static void free_g2(void) {
  if (g)
    free(*g);
}
static void h(void) {
  if (__VERIFIER_nondet_bool())
    exit(1);
}
static void f(void) {
  *g = safe_malloc_or_loop(sizeof(int));
  atexit(free_g1);
  h();
}
int main(void) {
  g = safe_malloc_or_loop(sizeof(int *));
  atexit(free_g2);
  f();
  free(*g);
  free(g);
  g = NULL;
  return 0;
}
