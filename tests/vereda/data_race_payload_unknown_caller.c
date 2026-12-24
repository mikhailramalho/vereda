// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^TRUE$
// A retained function pointer prevents an exhaustive list of callers.
#include <pthread.h>
#include <stdint.h>
#include <stdatomic.h>
static atomic_uint result;
__attribute__((noinline)) uintptr_t decode(void *arg) {
  return (uintptr_t)arg;
}
uintptr_t (*volatile exposed)(void *) = decode;
static void *worker(void *arg) {
  atomic_fetch_add(&result, decode(arg));
  return 0;
}
int main(void) {
  pthread_t t;
  if (exposed != decode) return 0;
  for (uintptr_t i = 0; i < 2; ++i) {
    pthread_create(&t, 0, worker, (void *)i);
    pthread_join(t, 0);
  }
}
