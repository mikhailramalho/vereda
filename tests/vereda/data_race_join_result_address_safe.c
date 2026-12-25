// RUN: --ub-data-race-check --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Main writes through the address of a join result while another thread writes
// a cell through an integer.
#include <pthread.h>
int cell[2];
void *worker(void *a) { cell[1] = 1; return &cell[1]; }
void *other(void *a) { *(int *)((long)&cell[0]) = 3; return 0; }
int main(void) {
  pthread_t t, u; void *r;
  if (pthread_create(&t, 0, worker, 0)) return 0;
  if (pthread_create(&u, 0, other, 0)) { pthread_join(t, 0); return 0; }
  pthread_join(t, &r);
  *(int *)(long)r = 2;
  pthread_join(u, 0);
  return 0;
}
