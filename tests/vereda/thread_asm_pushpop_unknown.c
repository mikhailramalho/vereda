// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^UNKNOWN$
// A register push and pop moves an arbitrary value, not the flags.
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static void *worker(void *a) { return 0; }
int main(void) {
  pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0);
  unsigned long x = 1234, y;
  __asm__ volatile ("push %1 ; pop %0" : "=r" (y) : "r" (x));
  if (y != x) reach_error();
  return 0;
}
