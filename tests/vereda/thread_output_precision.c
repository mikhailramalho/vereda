// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
#define INDEX 1
#include "thread_output_bytes.h"

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, writer, 0);
  int precision = __VERIFIER_nondet_uint() & 1;
  fprintf(stderr, "[%.*s] %.1s", precision, data, data);
  fprintf(stderr, "[%3$*1$.*2$s]", 4, precision, data);
  pthread_join(t, 0);
  return 0;
}
