// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdio.h>
static void *worker(void *u) {
  FILE *f = fopen("/dev/null", "w");
  fflush(f);   /* defined even when f is NULL */
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
