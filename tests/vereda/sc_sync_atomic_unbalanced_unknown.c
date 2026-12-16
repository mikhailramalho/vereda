// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A worker returning without releasing the verifier lock is outside admission.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
void *worker(void *p) { __VERIFIER_atomic_begin();
#ifdef VEREDA_NATIVE
 __VERIFIER_atomic_end();
#endif
 return 0; }
int main(void) { pthread_t a; pthread_create(&a,0,worker,0); pthread_join(a,0); }
