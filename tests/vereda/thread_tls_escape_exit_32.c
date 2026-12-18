// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
static _Thread_local int value;
static int *cell;
static void *worker(void *arg) { cell = &value; return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); *cell = 1; return 0; }
