// RUN: --property-file %S/properties/no-data-race.prp
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
static unsigned value;
static void *worker(void *arg) { unsigned result; (void)arg;
 __asm__ volatile("movl %1,%0" : "=r"(result) : "m"(value) : "memory");
 return 0; }
int main(void) { pthread_t t; if(pthread_create(&t, 0, worker, 0)) return 0;
 value = 1; pthread_join(t, 0); return 0; }
