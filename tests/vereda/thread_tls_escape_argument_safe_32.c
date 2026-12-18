// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
static _Thread_local int value = 7;
static int *cell;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void *worker(void *arg) { *(int *)arg = 9; return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, &value); pthread_join(t, 0); value = 8; return 0; }
