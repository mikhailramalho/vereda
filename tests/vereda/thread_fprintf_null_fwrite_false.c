// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
#include <pthread.h>
#include <stdio.h>
static void *worker(void *u) {
  FILE *f = fopen("/dev/null", "w");
  (void)fwrite("message", 1, 7, f);   /* f may be NULL: UB */
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
