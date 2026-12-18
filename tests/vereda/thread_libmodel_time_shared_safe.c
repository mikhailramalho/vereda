// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/no-overflow.prp
// RUN: -m64 --property-file %S/properties/no-overflow.prp
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <time.h>
static time_t shared;
static void *worker(void *arg) {
  (void)time(&shared);
  return 0;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_join(a, 0); pthread_create(&b, 0, worker, 0);
  pthread_join(b, 0);
  return 0;
}
