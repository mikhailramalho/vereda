// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^UNKNOWN$
#include <pthread.h>
#include <stdio.h>

FILE *other;

static void *worker(void *arg) {
  stdout = other;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  fwrite("ab", 1, 2, stdout);
  pthread_join(t, 0);
  return 0;
}
