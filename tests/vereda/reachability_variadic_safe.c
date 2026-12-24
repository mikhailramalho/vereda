// va_start, va_copy and va_end change their lists, not a private scalar.
// The endless loop keeps the ordinary bounds from finishing.
// RUN: -m32 --incremental-bmc --property unreach-call
// RUN: -m64 --k-induction --property unreach-call
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdarg.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int locked;
static int last;
static void report(int count, ...) {
  va_list args, copy;
  va_start(args, count);
  va_copy(copy, args);
  if (count > 0)
    last = va_arg(copy, int);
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
