// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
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
  pthread_create(&ids[1], 0, worker, 0);
  pthread_join(ids[0], 0);
  pthread_join(ids[1], 0);
  return 0;
}
