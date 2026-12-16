// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// SC sources are initialization 0 and main write 1; the child may run immediately. Native forces 0.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { int v = x; if (v != 0 && v != 1) reach_error(); return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); x = 1; pthread_join(t, 0); }

