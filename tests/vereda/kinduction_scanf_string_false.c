// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The next iteration observes the preceding string conversion.
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char text[4] = "";
  while (__VERIFIER_nondet_int()) {
    __VERIFIER_assert(text[0] != 'x');
    text[3] = 0;
    scanf("%3s", text);
  }
}
