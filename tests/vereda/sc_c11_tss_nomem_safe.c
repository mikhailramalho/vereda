// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// One thread: a value for a key from 32 on may need memory. Failing to get it
// leaves the key without a value; a null value needs none, and once a key has
// its memory, later values for it and for its neighbour succeed.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
int main(void) {
  tss_t keys[34];
  int x = 1, y = 2;
  for (int i = 0; i < 34; ++i)
    if (tss_create(&keys[i], 0) != thrd_success) reach_error();
  if (tss_set(keys[31], &x) != thrd_success) reach_error();
  if (tss_set(keys[32], 0) != thrd_success) reach_error();
  int rc = tss_set(keys[32], &x);
  if (rc == thrd_success) {
    if (tss_set(keys[32], &y) != thrd_success || tss_set(keys[33], &x) != thrd_success)
      reach_error();
    if (tss_get(keys[32]) != &y || tss_get(keys[33]) != &x) reach_error();
  } else if (rc != thrd_nomem || tss_get(keys[32])) {
    reach_error();
  }
  if (tss_get(keys[31]) != &x) reach_error();
  return 0;
}
