// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
// A nondeterministic recursive computation returns a pointer-carried integer.
int count(int n) { return n ? 1+count(n-1) : 0; }
void *worker(void *p) {
  int n=__VERIFIER_nondet_int(); __VERIFIER_assume(n>=0 && n<=3);
  return (void*)(long)(count(n)+2);
}
int main(void) {
  pthread_t id; void *r; pthread_create(&id,0,worker,0); pthread_join(id,&r);
  long v=(long)r; if (v<2 || v>5) reach_error(); return 0;
}
