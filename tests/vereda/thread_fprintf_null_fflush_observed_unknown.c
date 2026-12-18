// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^UNKNOWN$
#include <pthread.h>
#include <stdio.h>
static FILE *out;
static void *worker(void *unused) { fflush(NULL); return 0; }
int main(void) {
  out = tmpfile();
  if (!out) return 0;
  pthread_t t;
  if (pthread_create(&t, 0, worker, 0)) return 0;
  pthread_join(t, 0);
  volatile unsigned char byte = *(unsigned char *)out;
  (void)byte;
  return 0;
}
