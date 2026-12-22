// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: non-local jump at
// setcontext resumes after getcontext, so this never ends.
#include <ucontext.h>
ucontext_t ctx;
int main(void) {
  getcontext(&ctx);
  setcontext(&ctx);
  return 0;
}
