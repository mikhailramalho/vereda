// RUN: -m32
// RUN: -m64
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The return of main runs a handler read from a table, with main's value.
#define _DEFAULT_SOURCE
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int ready;
static void check(int status, void *arg) {
  if (ready && status != 3)
    reach_error();
}
static void other(int status, void *arg) {
  if (!ready)
    reach_error();
}
static void (*table[2])(int, void *) = {check, other};
int main(void) {
  on_exit(table[__VERIFIER_nondet_int() & 1], 0);
  ready = 1;
  return 3;
}
