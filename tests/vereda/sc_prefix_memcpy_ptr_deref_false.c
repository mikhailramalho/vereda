// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A shadow write without an identical ledger write must not exclude the error.
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <stdint.h>
#include <errno.h>
#include <stdio.h>
#include "../concurrency_native.h"
#ifndef VEREDA_NATIVE
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_atomic_begin(void);
extern void __VERIFIER_atomic_end(void);
#endif
static void *worker(void *arg) { return arg; }
int *gp; int x = 3;
int main(void) {
  int *src = &x; memcpy(&gp, &src, sizeof src); int v = *gp;
  pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0);
  if ((v == 3)) reach_error();
  return 0;
}
