// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// A filtered readonly check must not assume away the forced positive
// copy and thereby erase the reach_error following the input call.
#include <unistd.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return 1; }
__attribute__((used)) unsigned long __VERIFIER_nondet_ulong(void) { return 1; }
static const char b[1] = {'x'};
void reach_error(void);
int main(void) {
  read(0, (void *)b, 1);
  reach_error();
}
