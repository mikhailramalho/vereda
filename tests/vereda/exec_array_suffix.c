// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// RUN: -m64 --unwind 2 --ub-uninit-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The suffix can start on the null slot. An entry after it is never read.
#include <unistd.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char bad[1] = {'x'};
  char *args[] = {"a", "b", 0, bad};
  unsigned start = __VERIFIER_nondet_uint();
  if (start <= 2)
    execv("/nonexistent-vereda", args + start);
  return 0;
}
