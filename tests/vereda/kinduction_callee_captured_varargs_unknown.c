// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 3
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: k-induction with stateful intrinsic llvm.va_start
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Captured callee allocas are admitted, but the va_start/va_end exception
// still requires a private va_list. Removing the capture guard also admits
// this stateful intrinsic, losing the explicit refusal in both pointer widths.
// The program itself is safe: this checks the remaining admission boundary.
#include <stdarg.h>
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_abort(); }
va_list *escaped;
unsigned state = 7;
__attribute__((noinline)) void step(unsigned count, ...) {
  va_list args;
  escaped = &args;
  va_start(args, count);
  state = va_arg(args, unsigned);
  va_end(args);
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step(1, 7u);
    if (state != 7) reach_error();
  }
  return 0;
}
