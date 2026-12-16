// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each instance owns fresh SSA bindings. Candidate write values are 0 and 1;
// each join puts that instance's write before the final read, which must see 1.
// Native runs the first instance immediately, forcing its initial read to 0.
#include <pthread.h>
#include "../concurrency_native.h"
int x=0, y=0;
void *worker(void *arg) { int *p=arg; int v=*p; if (v != 0 && v != 1) reach_error(); *p=1; return 0; }
int main(void) { pthread_t a,b; pthread_create(&a,0,worker,&x); pthread_create(&b,0,worker,&y);
 pthread_join(a,0); pthread_join(b,0); if (x != 1 || y != 1) reach_error(); }
