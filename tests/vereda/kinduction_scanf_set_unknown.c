// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: scanf string target not already havocked
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Reading a string alone must not qualify its object for induction havoc.
#include <stdio.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char text[4] = "";
  int s = 0;
  while (scanf("%3[a-z]", text) == 1)
    if (s == 0) s = 1;
  __VERIFIER_assert(s != 2);
}
