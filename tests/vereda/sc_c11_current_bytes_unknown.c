// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// The number Vereda gives a thread is not one the program may read, here through
// a copy of the handle's bytes. The error is not reachable natively.
#include <threads.h>
#include <string.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static int bad;
static int worker(void *arg) {
  thrd_t self = thrd_current();
  unsigned char bytes[sizeof self];
  memcpy(bytes, &self, sizeof self);
  if (bytes[0] == 1 && bytes[1] == 0) bad = 1;
  return 0;
}
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, 0);
  if (bad) reach_error();
  return 0;
}
