// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^UNKNOWN$
#include <pthread.h>
#include <stdio.h>
static FILE *output;
static void *worker(void *unused) {
  fprintf(output, "message: %s (%d)\n", "hello", 7);
  return 0;
}
int main(void) {
  output = tmpfile();
  if (!output) return 0;
  pthread_t t;
  if (pthread_create(&t, 0, worker, 0)) return 0;
  volatile unsigned char byte = *(unsigned char *)output;
  (void)byte;
  pthread_join(t, 0);
  return 0;
}
