// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static unsigned long words[3];
static long test(long bit) {
  long result;
  __asm__ volatile ("btl %2,%1; sbb %0,%0" : "=r" (result) : "m" (words[1]), "Ir" (bit));
  return result;
}
static long constant(void) {
  long result;
  __asm__ volatile ("btl %2,%1; sbb %0,%0" : "=r" (result) : "m" (words[2]), "i" (3));
  return result;
}
static void *worker(void *arg) {
  long bit = sizeof(long)*8+3;
  __asm__ volatile ("lock; bts %1,%0" : "+m" (words[1]) : "Ir" (bit) : "memory");
  return 0;
}
int main(void) {
  words[0] = 1UL << (sizeof(long)*8-1);
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (test(sizeof(long)*8+3) != -1) reach_error();
  if (constant() != -1) reach_error();
  if (test(-1) != -1 || test(0) != 0) reach_error();
  return 0;
}
