// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdio.h>
static FILE *out;
static void *worker(void *u) {
  fflush(out);   /* fflush(NULL) is defined: flushes all streams */
  return 0;
}
int main(void) {
  out = fopen("/dev/null", "w");
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
