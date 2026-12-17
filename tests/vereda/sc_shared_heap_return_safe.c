// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A join result can name a heap object constructed while collecting its worker.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
void *worker(void *arg) { int *p=calloc(2,sizeof(int)); if(p) p[1]=71; return p; }
int main(void) {
 pthread_t t; void *result;
 pthread_create(&t,0,worker,0); pthread_join(t,&result);
 int *p=result; if(p && (p[1] != 71 || p[0]!=0)) reach_error(); return 0;
}
