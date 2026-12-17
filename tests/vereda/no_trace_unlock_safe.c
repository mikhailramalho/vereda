// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "sc_posix_review.h"
#include <stdatomic.h>
pthread_mutex_t m; int x;
void *writer(void *p) { pthread_mutex_lock(&m); x=1; pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t t; pthread_mutex_init(&m,0); pthread_create(&t,0,writer,0); pthread_mutex_lock(&m); while(!x) { pthread_mutex_unlock(&m); pthread_mutex_lock(&m); } A(x==1); pthread_mutex_unlock(&m); pthread_join(t,0); }
