// The header says aligned_alloc returns aligned memory, here for an alignment
// that is no constant; the program's own body does not.
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdlib.h>
static _Alignas(16) char pool[32];
void *aligned_alloc(size_t align, size_t n) { return pool + 1; }
int main(int argc, char **argv) {
  size_t align = argc > 1 ? 16 : 8;
  char *p = aligned_alloc(align, 16);
  assert((size_t)p % align == 1);
  return 0;
}
