// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>

int *data;

void *worker(void *arg) {
  data[(uintptr_t)arg] = 1;
  return 0;
}

int main(void) {
  pthread_t t;
  data = malloc(sizeof(*data));
  if (!data) return 0;
  pthread_create(&t, 0, worker, (void *)(uintptr_t)0);
  pthread_join(t, 0);
  free(data);
}
