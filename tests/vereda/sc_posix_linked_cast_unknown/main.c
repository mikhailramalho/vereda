// RUN: -m64 --property-file %S/../properties/unreach-call.prp
// RUN: -m32 --property-file %S/../properties/unreach-call.prp
// FILES: worker.c
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include <semaphore.h>

extern void *worker(void *);

int main(void) {
  pthread_t t;
  sem_t sem;
  pthread_barrier_t barrier;
  pthread_create(&t, 0, worker, 0);
  sem_init(&sem, 0, 1);
  // A matching LLVM union name after linking cannot justify this cast.
  sem_init((sem_t *)&barrier, 0, 1);
  pthread_join(t, 0);
  return 0;
}
