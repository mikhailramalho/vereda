// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
#define INDEX 1
#include "thread_output_bytes.h"

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, writer, 0);
  pthread_join(t, 0);
  size_t n = __VERIFIER_nondet_uint() ? (size_t)-1 / 2 + 1 : 1;
  fwrite(data, 2, n, stdout);
  return 0;
}
