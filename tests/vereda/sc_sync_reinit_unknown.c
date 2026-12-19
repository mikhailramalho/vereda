// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The SC walk refuses this program, which calls no error function; the
// thread invariant proves it.
// Reinitializing an already used mutex is outside admission.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
void *worker(void *p) { pthread_mutex_lock(&m); pthread_mutex_unlock(&m);
#ifndef VEREDA_NATIVE
 pthread_mutex_init(&m,0);
#endif
 return 0; }
int main(void) { pthread_t a; pthread_create(&a,0,worker,0); pthread_join(a,0); }
