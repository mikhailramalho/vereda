// RUN: -m32 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
#include <stdarg.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned *saved;
unsigned state = 2;
void save(int n, ...) {
  va_list args;
  va_start(args, n);
  saved = va_arg(args, unsigned *);
  va_end(args);
}
void step(void) {
  unsigned value = 2;
  save(1, &value);
  state = value;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 2) reach_error();
  }
}
