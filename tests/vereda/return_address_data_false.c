// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
int global;
static char bytes[8];
int main(void) {
  void *p = __builtin_return_address(0);
  assert(__builtin_return_address(0) == p);
  volatile uintptr_t bits = (uintptr_t)p;
  void *q = (void *)bits;
  assert(q == p);
  void *volatile saved = q;
  assert(saved == p);
  int local;
  int *heap = malloc(sizeof(int));
  assert(p != (void *)&global);
  assert((uintptr_t)p != (uintptr_t)&global);
  assert(q != (void *)&bytes[3]);
  assert(q != (void *)&local);
  assert(!heap || saved != (void *)heap);
  free(heap);
  assert(p == (void *)&global);
}
