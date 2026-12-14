// RUN: -m32 --unwind 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// Byte-swapped addresses compared: InstCombine sees through bswap to the
// pointers, so the conversions must be kept (#1667).
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }
#if UINTPTR_MAX > 0xffffffffu
#define SWAP __builtin_bswap64
#else
#define SWAP __builtin_bswap32
#endif

int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  uintptr_t a = SWAP((uintptr_t)p);
  free(p);
  int *q = malloc(4);
  if (!q) return 0;
  if (SWAP((uintptr_t)q) == a) reach_error();
  free(q);
  return 0;
}
