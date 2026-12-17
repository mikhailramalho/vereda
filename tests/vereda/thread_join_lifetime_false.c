// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure
#include <pthread.h>

int global, seen;
void *worker(void *arg) {
  int local = 42;
  int *alias = &local;
  return alias;
}

int main(void) {
  pthread_t t;
  void *result;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, &result);
  int *alias = result;
  seen = *alias;
}
