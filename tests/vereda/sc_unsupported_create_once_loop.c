// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL
// A create in a one-iteration loop is finite, including when optimization folds it.
#include <pthread.h>
#include "../concurrency_native.h"
void *worker(void *arg) { return 0; }
int main(void) { pthread_t t; for(int i=0;i<1;++i) {
 pthread_create(&t,0,worker,0); pthread_join(t,0); } }
