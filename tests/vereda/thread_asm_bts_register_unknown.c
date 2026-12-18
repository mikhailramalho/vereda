// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^UNKNOWN$
// The asm names its word only through a register: it is refused, not lowered.
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static unsigned int w;
static void *worker(void *a) {
  __asm__ volatile ("btsl %1,(%0)" : : "r" (&w), "r" (3));
  return 0;
}
int main(void) {
  pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0);
  if (*(volatile unsigned *)&w == 8) reach_error();
  return 0;
}
