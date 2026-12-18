// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^UNKNOWN$
#include <pthread.h>
#include <stdio.h>
static char text[] = "hello";
static char format[] = "%s";
static void *worker(void *unused) { return 0; }
int main(void) {
  pthread_t t;
  int count;
  if (pthread_create(&t, 0, worker, 0)) return 0;
  fprintf(stderr, "%s%n", text, &count);
  pthread_join(t, 0);
  return 0;
}
