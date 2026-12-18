// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
#include <pthread.h>
#include <string.h>
#include <stdlib.h>
static void *worker(void *unused) {
  char *p = strdup("ordinary allocation");
  if (p && strcmp(p, "ordinary allocation")) abort();
  return 0;
}
int main(void) {
  pthread_t t;
  if (pthread_create(&t, 0, worker, 0)) return 0;
  pthread_join(t, 0);
  return 0;
}
