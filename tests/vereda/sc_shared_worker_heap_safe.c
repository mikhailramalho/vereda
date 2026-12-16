// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Joined worker writes must be visible; disjoint bytes retain their initial value.
#include <pthread.h>
#include "../concurrency_native.h"
#include <stdlib.h>
int *slot;
void *worker(void *arg) { int *p=calloc(2,sizeof(int)); if(p) {p[1]=51; slot=p;} return 0; }
int main(void) {
 pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 if(slot && (slot[1] != 51 || slot[0]!=0)) reach_error(); return 0;
}
