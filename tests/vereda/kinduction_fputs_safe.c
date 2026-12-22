// RUN: -m32 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
// The output model's volatile string read contributes no loop writes.
#include <stdio.h>
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned i;
static void count(const char *text) {
  i = 0;
  while (i < 100) {
    fputs(text, stdout);
    i += __VERIFIER_nondet_uint() & 1;
  }
}
int main(void) {
  count((__VERIFIER_nondet_uint() & 1) ? "left" : "right");
  if (i != 100) reach_error();
}
