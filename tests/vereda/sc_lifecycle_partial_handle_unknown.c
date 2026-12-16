// RUN: --property-file %S/properties/unreach-call.prp --unwind 4
// EXPECT: ^VERIFICATION UNKNOWN
// A byte overwrite must not preserve a small internal token by coincidence.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=1; return 0; }
int main(void) {
 volatile pthread_t t; pthread_create((pthread_t *)&t,0,worker,0);
#ifndef VEREDA_NATIVE
 ((volatile unsigned char *)&t)[sizeof(t)-1]=0;
#endif
 pthread_join(t,0); if(x!=1) reach_error(); return 0;
}
