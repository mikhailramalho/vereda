// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^UNKNOWN$
// The execution engine refuses this synchronization layout; the static proof
// must still refuse the real race.
// EXPECT-NOT: Static race check
#include <pthread.h>
struct cell { pthread_mutex_t lock; int data; };
struct cell cells[2] = {{PTHREAD_MUTEX_INITIALIZER, 0},
                        {PTHREAD_MUTEX_INITIALIZER, 0}};
static void *worker(void *arg) {
  (void)arg;
  struct cell *p = &cells[1];
  pthread_mutex_lock(&p->lock);
  p->data = 1;
  pthread_mutex_unlock(&p->lock);
  return 0;
}
int main(void) {
  pthread_t ids[2];
  pthread_create(&ids[0], 0, worker, 0);
  cells[1].data = 2;
  pthread_join(ids[0], 0);
  
  return 0;
}
