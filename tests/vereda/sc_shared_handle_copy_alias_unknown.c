// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
// Copied opaque identities cannot become numeric data through a shared alias.
pthread_t copies[2]; pthread_t *alias;
void *worker(void *arg) { return 0; }
int main(void) {
 pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 int which=__VERIFIER_nondet_int(); __VERIFIER_assume(which>=0 && which<2);
 copies[which]=t; alias=&copies[which];
#ifndef VEREDA_NATIVE
 if(*alias==1) reach_error();
#endif
 return 0;
}
