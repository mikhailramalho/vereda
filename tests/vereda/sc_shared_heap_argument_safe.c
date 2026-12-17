// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Joined worker writes must be visible; disjoint bytes retain their initial value.
#include <pthread.h>
#include "../concurrency_native.h"
#include <stdlib.h>
struct item { int x; int a[2]; };
void *worker(void *arg) { struct item *p=arg; p->a[1]=21; return p; }
int main(void) {
 pthread_t t; struct item *p=calloc(1,sizeof(*p)); if(!p) return 0;
 pthread_create(&t,0,worker,p); void *result; pthread_join(t,&result);
 if(p->a[1] != 21 || p->x!=0 || result!=p) reach_error(); return 0;
}
