// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Joined worker writes must be visible; disjoint bytes retain their initial value.
#include <pthread.h>
#include "../concurrency_native.h"
struct item { int a; int b[2]; } data[2];
int selector;
void *worker(void *arg) { data[selector].b[1]=9; data[1-selector].a=4; return 0; }
int main(void) {
 pthread_t t; selector=__VERIFIER_nondet_int(); __VERIFIER_assume(selector>=0 && selector<2);
 pthread_create(&t,0,worker,0); pthread_join(t,0);
 if (data[selector].b[1] != 9 || data[1-selector].a!=4 || data[selector].a!=0) reach_error(); return 0;
}
