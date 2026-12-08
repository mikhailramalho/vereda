// RUN: -m32 --k-induction --property unreach-call --max-k-step 3
// RUN: -m64 --k-induction --property unreach-call --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The output model's volatile string read contributes no loop writes.
#include <stdio.h>
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
static void count(void) {
  unsigned i = 0;
  while (i < 100) {
    puts("x");
    if (i == 1) reach_error();
    ++i;
  }
}
int main(void) { count(); }
