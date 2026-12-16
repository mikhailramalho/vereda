// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Resolved fixed array cells are admitted. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
int arr[2]={0,0};
void *worker(void *a) { arr[1]=1; return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); }
