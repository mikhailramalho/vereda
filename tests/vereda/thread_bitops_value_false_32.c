// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static unsigned long word[2];
static void *worker(void *arg) {
  long bit = sizeof(long) * 8 + 3;
  __asm__ volatile ("lock; bts %1,%0" : "+m" (word[0]) : "Ir" (bit) : "memory");
  if (word[1] != 8) reach_error();
  __asm__ volatile ("lock; btc %1,%0" : "+m" (word[0]) : "Ir" (bit) : "memory");
  __asm__ volatile ("lock; btr %1,%0" : "+m" (word[0]) : "Ir" (0L) : "memory");
  return 0;
}
int main(void) {
  word[0] = 1;
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (word[0] == 0 || word[1] != 0) reach_error();
  return 0;
}
