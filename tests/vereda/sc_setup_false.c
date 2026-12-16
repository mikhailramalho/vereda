// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The violation follows aggregate, heap and loop setup, before any spawn.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
void *worker(void *p) { return p; }
int main(void) {
  int a[3] = {0, 0, 0};
  int *p = malloc(sizeof(int));
  if (!p) return 0;
  for (int i = 0; i < 3; ++i) a[i] = i;
  *p = a[2];
  if (*p == 2) reach_error();
  free(p);
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
