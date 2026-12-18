// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^UNKNOWN$
// A trap the program may resume (WARN) stays refused in threads.
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static void *worker(void *a) { return 0; }
int main(void) {
  pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0);
  __asm__ volatile ("ud2");
  reach_error();
  return 0;
}
