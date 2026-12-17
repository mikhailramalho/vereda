// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "sc_posix_review.h"
#include <stdatomic.h>
int x;
void *writer(void *p) { __atomic_store_n(&x,1,__ATOMIC_SEQ_CST); return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,writer,0); while(!__sync_bool_compare_and_swap(&x,1,2)) {} pthread_join(t,0); A(__atomic_load_n(&x,__ATOMIC_SEQ_CST)==2); }
