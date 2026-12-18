// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
static unsigned long word;
static void *worker(void *arg) {
  __asm__ volatile ("bts %1,%0" : "+m" (word) : "Ir" (1L) : "memory");
  return 0;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
  return 0;
}
