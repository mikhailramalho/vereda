// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --unwind 5 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include "../concurrency_native.h"
// The third worker can remain before its write when main checks the array.
#ifdef VEREDA_NATIVE
#undef pthread_create
static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
#endif
int a[3];
void *worker(void *p) {
#ifdef VEREDA_NATIVE
  if ((long)p==2) pthread_mutex_lock(&gate);
#endif
  a[(long)p]=1; return 0;
}
int main(void) {
#ifdef VEREDA_NATIVE
  pthread_mutex_lock(&gate);
#endif
  pthread_t id[3];
  for (long i=0;i<3;i++) pthread_create(&id[i],0,worker,(void*)i);
  for (int i=0;i<2;i++) pthread_join(id[i],0);
  if (a[0]+a[1]+a[2]!=3) reach_error();
  return 0;
}
