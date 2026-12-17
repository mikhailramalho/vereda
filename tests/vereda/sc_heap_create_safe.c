// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

#include <stdlib.h>

int x;

void *worker(void *arg) {
  __atomic_fetch_add(&x, 1, __ATOMIC_SEQ_CST);
  return 0;
}

int main(void) {
  pthread_t *handles = malloc(2 * sizeof(*handles));
  if (!handles) return 0;
  for (int i = 0; i < 2; ++i)
    pthread_create(&handles[i], 0, worker, 0);
  for (int i = 0; i < 2; ++i)
    pthread_join(handles[i], 0);
  free(handles);
  if (x != 2) reach_error();
}
