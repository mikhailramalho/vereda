// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL
#include <pthread.h>
#include "../concurrency_native.h"
void *increment(void *arg) {
  ++*(int *)arg;
  return 0;
}
void *forward(void *arg) {
  pthread_t t;
  pthread_create(&t, 0, increment, arg);
  pthread_join(t, 0);
  return 0;
}
__attribute__((noinline)) int run(int n) {
  int local = n;
  pthread_t t;
  pthread_create(&t, 0, forward, &local);
  pthread_join(t, 0);
  return local;
}
int main(void) {
  int a = run(2), b = run(5);
  if (a != 3 || b != 6) reach_error();
}
