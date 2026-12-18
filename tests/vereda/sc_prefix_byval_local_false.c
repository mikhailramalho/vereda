// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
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
struct B { int a[8]; }; static int get(struct B b) { return b.a[6]; }
int main(void) {
  struct B l = {{0}}; l.a[6] = 9; int v = get(l);
  pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0);
  if ((v == 9)) reach_error();
  return 0;
}
