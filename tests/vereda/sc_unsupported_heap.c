// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Reached excluded construct: heap. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
#include <stdlib.h>
void *worker(void *a) { x = 1; return 0; }
int main(void) { pthread_t t; void *p = malloc(4); pthread_create(&t, 0, worker, 0); pthread_join(t, 0); free(p); }
