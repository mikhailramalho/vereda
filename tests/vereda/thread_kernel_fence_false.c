// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static void *worker(void *p) { (void)p; int value = 7;
 __asm__ volatile("sfence" : : : "memory");
 __asm__ volatile("lfence" : : : "memory");
 __asm__ volatile("mfence" : : : "memory");
 if (value == 7) reach_error(); return 0; }
int main(void) { pthread_t t; if (pthread_create(&t, 0, worker, 0)) return 0; pthread_join(t, 0); return 0; }
