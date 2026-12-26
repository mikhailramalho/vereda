// A symbolic memset length can reach the parent write.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <string.h>
unsigned __VERIFIER_nondet_uint(void);
static char data[48];
static void *worker(void *p) {
  memcpy(data + 16, data, 8);
  memmove(data + 20, data + 16, 8);
  unsigned n = __VERIFIER_nondet_uint();
  if (n <= 12) memset(data + 28, 42, n);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  data[32] = 1;
  pthread_join(t, 0);
  return data[32];
}
