// RUN: --memory-model tso --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
extern void reach_error(void);

int x, y;
extern int __VERIFIER_nondet_int(void);

void *worker(void *arg) {
  int *p = __VERIFIER_nondet_int() ? &x : &y;
  *p = 1;
  *p = 2;
  if (*p != 2) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  if (x == 3 || y == 3) reach_error();
  pthread_join(t, 0);
  if (x != 2 && y != 2) reach_error();
}
