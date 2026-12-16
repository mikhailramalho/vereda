// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Joined worker writes must be visible; disjoint bytes retain their initial value.
#include <pthread.h>
#include "../concurrency_native.h"
union bytes { unsigned int word; unsigned char byte[sizeof(unsigned int)]; } data;
void *worker(void *arg) { data.word=0; data.byte[1]=17; return 0; }
int main(void) {
 pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 unsigned int expected=0; ((unsigned char *)&expected)[1]=17;
 if (data.word != expected) reach_error(); return 0;
}
