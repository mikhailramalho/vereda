// RUN: --k-induction-parallel --property-file %S/properties/unreach-call.prp
// EXPECT: Threads detected, using bounded SC exploration without induction
// EXPECT: ^VERIFICATION FAILED$
// The worker can write between two observations of the same cell.
#include <pthread.h>
#include <stdatomic.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
static atomic_int ready;
#else
extern void reach_error(void);
#endif

atomic_int cell;
void *worker(void *arg) {
#ifdef VEREDA_NATIVE
  while (!ready) {}
#endif
  cell = 7;
  return 0;
}

int main(void) {
  pthread_t t;
  cell = 2;
  pthread_create(&t, 0, worker, 0);
  int sum = 0;
  for (int i = 0; i < 3; ++i) {
    sum += cell;
#ifdef VEREDA_NATIVE
    ready = 1;
    while (cell != 7) {}
#endif
  }
  pthread_join(t, 0);
  if (sum == 16) reach_error();
  return 0;
}
