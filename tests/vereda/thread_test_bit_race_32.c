// RUN: -m32 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static unsigned long words[3];
static long test(long bit) {
  long result;
  __asm__ volatile ("bt %2,%1; sbb %0,%0" : "=r" (result) : "m" (words[1]), "Ir" (bit));
  return result;
}
static void *worker(void *arg) {
  long bit = sizeof(long)*8+3;
  __asm__ volatile ("lock; bts %1,%0" : "+m" (words[1]) : "Ir" (bit) : "memory");
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  (void)test(sizeof(long)*8+3);
  pthread_join(t, 0);
  return 0;
}
