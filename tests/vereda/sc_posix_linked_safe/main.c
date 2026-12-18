// RUN: -m64 --property-file %S/../properties/unreach-call.prp
// RUN: -m32 --property-file %S/../properties/unreach-call.prp
// FILES: worker.c
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <semaphore.h>

extern void reach_error(void);
extern void *worker(void *);

int main(void) {
  pthread_t t;
  pthread_barrier_t barrier;
  sem_t sem;
  pthread_create(&t, 0, worker, 0);
  pthread_barrier_init(&barrier, 0, 1);
  int r = pthread_barrier_wait(&barrier);
  sem_init(&sem, 0, 1);
  sem_wait(&sem);
  pthread_join(t, 0);
  if (r != PTHREAD_BARRIER_SERIAL_THREAD)
    reach_error();
  return 0;
}
