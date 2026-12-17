// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Joined worker writes must be visible; disjoint bytes retain their initial value.
#include <pthread.h>
#include "../concurrency_native.h"
#include <stdlib.h>
struct item { int x; struct item *next; };
struct item *root;
void *worker(void *arg) { root->next->x=31; return 0; }
int main(void) {
 pthread_t t; struct item *first=malloc(sizeof(*first)); if(!first) return 0;
 struct item *next=calloc(1,sizeof(*next)); if(!next) return 0;
 first->next=next; root=first;
 pthread_create(&t,0,worker,0); pthread_join(t,0);
 if(next->x != 31) reach_error(); return 0;
}
