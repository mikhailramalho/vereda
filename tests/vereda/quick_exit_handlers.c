// RUN: -m32
// RUN: -m64
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// quick_exit runs at_quick_exit's handlers, last first, and none of atexit's
// (C17 7.22.4.7p2); exit runs only atexit's.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int order, quick;
static void first(void) {
  if (!quick || order != 2)
    reach_error();
}
static void second(void) { order = order * 10 + 2; }
static void normal(void) {
  if (quick)
    reach_error();
}
static void (*table[1])(void) = {second};
int main(void) {
  at_quick_exit(first);
  atexit(normal);
  at_quick_exit(table[0]);
  if (__VERIFIER_nondet_int())
    exit(0);
  quick = 1;
  quick_exit(0);
}
