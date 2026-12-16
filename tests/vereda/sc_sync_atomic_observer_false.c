// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// Ordinary observations cannot enter an atomic region between its writes.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
int x;
void *writer(void *p) { __VERIFIER_atomic_begin(); x=1; x=2; __VERIFIER_atomic_end(); return 0; }
void *reader(void *p) { if (x==2) reach_error(); return 0; }
int main(void) { pthread_t a,b; pthread_create(&a,0,writer,0); pthread_create(&b,0,reader,0); pthread_join(a,0); pthread_join(b,0); }
