// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
#include <pthread.h>
#include <stdio.h>

char buf[2];

static void *worker(void *arg) {
  (void)arg;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  fwrite(buf, 1, 3, stderr);
  pthread_join(t, 0);
  return 0;
}
