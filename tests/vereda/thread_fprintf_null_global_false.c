// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
#include <pthread.h>
#include <stdio.h>
static FILE *out;
static void *worker(void *u) {
  fprintf(out, "x %d\n", 1);   /* out may be NULL: UB */
  return 0;
}
int main(void) {
  out = fopen("/dev/null", "w");
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
