// RUN: --unwind 9
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The address of a join result agrees with the pointer returned, whether it
// names a global, a local of main, one past an array, a number or null.
#include <pthread.h>
#include "../concurrency_native.h"
#ifdef VEREDA_NATIVE
#define check(c) do { if (!(c)) reach_error(); } while (0)
#else
#include <assert.h>
#define check assert
#endif
struct S { int a, b; } g[2];
static int kind;
void *worker(void *local) {
  switch (kind) {
  case 0: return &g[1].b;
  case 1: return &((struct S *)local)->b;
  case 3: return &g[2];
  case 4: return (void *)5000L;
  default: return 0;
  }
}
int main(void) {
  struct S local;
  local.b = 6;
  pthread_t t;
  void *r;
  g[1].b = 5;
  kind = __VERIFIER_nondet_int();
  if (kind < 0 || kind > 5) return 0;
  if (pthread_create(&t, 0, worker, &local)) return 0;
  pthread_join(t, &r);
  long a = (long)r;
  int *p = (int *)a;
  if (kind == 0) check(p == &g[1].b && *p == 5);
  if (kind == 1) check(p == &local.b && *p == 6);
  if (kind == 3) check(a - (long)g == 2 * sizeof *g);
  if (kind == 4) check(a == 5000);
  if (kind == 5) check(!a && !p);
  return 0;
}
