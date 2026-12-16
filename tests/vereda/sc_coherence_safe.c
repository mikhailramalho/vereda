// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// SC cannot read 2 then 1: the source of a later read cannot precede an earlier source.
// Native runs reader first, so both reads see initialization 0.
#include <pthread.h>
#include "../concurrency_native.h"
int x=0;
void *reader(void *arg) { int a=x; int b=x; if (a == 2 && b == 1) reach_error(); return 0; }
void *writer(void *arg) { x=1; x=2; return 0; }
int main(void) { pthread_t a,b; pthread_create(&a,0,reader,0); pthread_create(&b,0,writer,0);
 pthread_join(a,0); pthread_join(b,0); }
