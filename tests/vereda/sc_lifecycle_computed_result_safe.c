// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --unwind 5 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
// A computed integer result crosses both recursion and pthread_join.
int count(int n) { return n ? 1+count(n-1) : 0; }
void *worker(void *p) { return (void*)(long)count(3); }
int main(void) {
  pthread_t id; void *r;
  pthread_create(&id,0,worker,0); pthread_join(id,&r);
  if ((long)r!=3) reach_error();
  return 0;
}
