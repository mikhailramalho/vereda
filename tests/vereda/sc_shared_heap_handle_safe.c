// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// RUN: -m32 --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
#include <stdlib.h>
void *worker(void *arg) { return 0; }
int main(void) {
 pthread_t *h=calloc(1,sizeof(*h)); if(!h) return 0;
 pthread_create(h,0,worker,0); pthread_join(*h,0); return 0;
}
