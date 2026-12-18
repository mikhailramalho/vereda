// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
#define INDEX 3
#include "thread_output_bytes.h"

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, writer, 0);
  size_t size = __VERIFIER_nondet_uint() & 2;
  size_t count = __VERIFIER_nondet_uint() & 2;
  fwrite(data, size, count, stdout);
  pthread_join(t, 0);
  return 0;
}
