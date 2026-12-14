// RUN: -m32 --k-induction --max-k-step 7 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 7 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Each two-byte store advances one byte, so it writes past the prefix of one
// byte per iteration: the store of iteration 4 clears byte 5.
#include <string.h>
extern void __VERIFIER_error(void);
typedef unsigned short __attribute__((may_alias)) alias16;
static _Alignas(2) unsigned char bytes[128];
int main(void) {
  memset(bytes, 1, sizeof bytes);
  for (unsigned i = 0; i < 100; ++i) {
    if (i == 6 && bytes[5] == 0) __VERIFIER_error();
    if (i % 2 == 0) *(alias16 *)&bytes[i] = 0;
  }
}
