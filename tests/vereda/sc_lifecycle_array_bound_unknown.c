// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// RUN: --unwind 1 --no-unwinding-assertions --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Incomplete handle-array loops must retain their coverage obligation.
#include <pthread.h>
#include "../concurrency_native.h"
// Three distinct handle cells and pointer-carried loop-index arguments.
int a[3];
void *worker(void *p) { a[(long)p]=1; return 0; }
int main(void) {
  pthread_t id[3];
  for (long i=0;i<3;i++) pthread_create(&id[i],0,worker,(void*)i);
  for (int i=0;i<3;i++) pthread_join(id[i],0);
  if (a[0]+a[1]+a[2]!=3) reach_error();
  return 0;
}
