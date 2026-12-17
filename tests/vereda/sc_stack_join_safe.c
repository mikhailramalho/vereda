// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
void *worker(void *arg) {
  *(int *)arg += 3;
  return 0;
}
int main(void) {
  int a = 1, b = 4, flag = __VERIFIER_nondet_int();
  pthread_t t;
  pthread_create(&t, 0, worker, flag ? &a : &b);
  pthread_join(t, 0);
  if (a + b != 8 || a != (flag ? 4 : 1)) reach_error();
}
