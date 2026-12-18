// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
#include <pthread.h>
#include <stdlib.h>

_Thread_local int *keep;

void *w(void *a) { return 0; }

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, w, 0);
  pthread_join(t, 0);
  keep = malloc(4);
  keep = 0;
  return 0;
}
