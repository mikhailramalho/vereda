// RUN: -m32
// RUN: -m64
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// exit gives on_exit's handlers its status and their argument, and runs them
// with atexit's in one list, last first. A handler's own exit changes the
// status for the handlers left.
#define _DEFAULT_SOURCE
#include <stdlib.h>
extern void reach_error(void);
static int order, data;
static void first(int status, void *arg) {
  if (order != 32 || status != 7 || arg != &data)
    reach_error();
}
static void second(void) {
  order = order * 10 + 2;
  exit(7);
}
static void third(int status, void *arg) {
  if (status == 300 && !arg)
    order = 3;
}
int main(void) {
  on_exit(first, &data);
  atexit(second);
  on_exit(third, 0);
  exit(300);
}
