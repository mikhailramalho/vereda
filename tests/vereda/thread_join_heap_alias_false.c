// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure
#include <pthread.h>
#include <stdlib.h>

int seen;
void *worker(void *arg) {
  int *p = malloc(2 * sizeof(int));
  if (!p) return 0;
  p[1] = 17;
  return p;
}

int main(void) {
  pthread_t t;
  void *result;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, &result);
  if (result) {
    int *alias = (int *)result + 1;
    free(result);
    seen = *alias;
  }
}
