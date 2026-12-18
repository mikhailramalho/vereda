// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static void *worker(void *a) {
  unsigned long flags;
  __asm__ volatile ("pushf ; pop %0" : "=rm" (flags) : : "memory");
  if (!(flags & 2)) reach_error();
  return 0;
}
int main(void) {
  pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0);
  return 0;
}
