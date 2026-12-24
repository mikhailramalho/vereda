// The variadic callee itself writes the scalar the error branch compares.
// RUN: -m32 --incremental-bmc --property unreach-call
// RUN: -m64 --k-induction --property unreach-call
// EXPECT-NOT: exclude all error calls
// EXPECT: ^VERIFICATION FAILED$
#include <stdarg.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int locked;
static void report(int count, ...) {
  va_list args, copy;
  va_start(args, count);
  va_copy(copy, args);
  if (count > 0)
    locked = va_arg(copy, int);
  va_end(copy);
  va_end(args);
}
static void unlock(void) {
  if (locked != 0)
    reach_error();
}
int main(void) {
  while (1) {
    int n = __VERIFIER_nondet_int();
    report(1, n);
    unlock();
    locked = 0;
  }
}
