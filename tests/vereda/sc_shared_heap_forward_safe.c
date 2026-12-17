// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Forward a worker allocation through a shared cell and a second create argument.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int *root,*copy;
void *producer(void *arg) { root=calloc(2,sizeof(int)); return 0; }
void *consumer(void *arg) { int *p=arg; p[1]=81; return 0; }
int main(void) {
 pthread_t a,b; pthread_create(&a,0,producer,0); pthread_join(a,0);
 if(!root) return 0; copy=root;
 pthread_create(&b,0,consumer,copy); pthread_join(b,0);
 if(copy[1] != 81 || copy[0]!=0) reach_error(); return 0;
}
