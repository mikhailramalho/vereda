// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
#include <stdlib.h>
#include <stdint.h>
uintptr_t address;
void *worker(void *arg) { int *p=calloc(2,sizeof(int)); if(p) {p[1]=61; address=(uintptr_t)p;} return 0; }
int main(void) {
 pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 int *p=(int *)address;
 if(address && (p[1] != 61 || p[0]!=0)) reach_error(); return 0;
}
