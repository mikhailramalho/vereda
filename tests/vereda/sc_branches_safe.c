// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Join orders either branch write before main read, so its only sources are 1 and 2. Native chooses 1.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { if (__VERIFIER_nondet_int()) x = 1; else x = 2; return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0);
 if (x != 1 && x != 2) reach_error(); }

