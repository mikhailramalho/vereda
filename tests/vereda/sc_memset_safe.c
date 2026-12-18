// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <string.h>
#include "../concurrency_native.h"
int x=0;
void *worker(void *arg) { memset(&x,0,sizeof x); return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0); }
