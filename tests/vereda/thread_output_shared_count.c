// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define INDEX 5
#include "thread_output_bytes.h"

static size_t items;
int main(void) {
  pthread_t t;
  items = __VERIFIER_nondet_uint() & 3;
  pthread_create(&t, 0, writer, 0);
  pthread_join(t, 0);
  size_t size = __VERIFIER_nondet_uint() & 2;
  size_t written = fwrite(data, size, items, stdout);
  __VERIFIER_assert(written <= items);
  __VERIFIER_assert(size || written == 0);
  return 0;
}
