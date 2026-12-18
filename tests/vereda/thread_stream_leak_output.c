// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdio.h>
static void *worker(void *u) {
  FILE *f = tmpfile();
  if (f) fprintf(f, "x %d\n", 1);
  return 0;   /* never closed */
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
