// RUN: -m32 --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
static _Thread_local int value = 7;
static int *cell;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void *worker(void *arg) { pthread_mutex_lock(&lock); int *p = cell; pthread_mutex_unlock(&lock); value = 3; *p = 9; return 0; }
static void *owner(void *arg) { pthread_t t; pthread_mutex_lock(&lock); cell = &value; pthread_mutex_unlock(&lock); pthread_create(&t, 0, worker, 0); value = 8; pthread_join(t, 0); return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, owner, 0); pthread_join(t, 0); return 0; }
