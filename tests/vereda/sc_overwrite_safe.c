// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// SC sources are exactly 1 and 2: initialization precedes create. Native harness forces source 1.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { int v = x; if (v != 1 && v != 2) reach_error(); return 0; }
int main(void) { pthread_t t; x = 1; pthread_create(&t, 0, worker, 0); x = 2; pthread_join(t, 0); }

