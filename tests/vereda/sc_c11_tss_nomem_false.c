// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// One thread: the value for the 33rd key may find no memory.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
// The C library gets the memory for the key's block here.
void *calloc(size_t n, size_t size) { return 0; }
#else
extern void reach_error(void);
#endif
int main(void) {
  tss_t keys[33];
  int x = 1;
  for (int i = 0; i < 33; ++i)
    if (tss_create(&keys[i], 0) != thrd_success) return 0;
  tss_set(keys[32], &x);
  if (tss_get(keys[32]) != &x) reach_error();
  return 0;
}
