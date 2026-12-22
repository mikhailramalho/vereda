// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Retaining functions in llvm.compiler.used and llvm.used must not prevent
// either the external call before exit or the stack cell proof (#2217).
#include <stdlib.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void log_failure(unsigned);
__attribute__((used)) static int dead(void) { return 1; }
__attribute__((used, retain)) static int retained(void) { return 2; }

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n & 1u) {
    log_failure(n);
    exit(1);
  }
  unsigned a[2] = {n, 0};
  while (a[1] != a[0])
    a[1] += 2;
  return 0;
}
