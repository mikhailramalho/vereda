// Synchronous byte input does not expose its private buffer to other calls.
// RUN: -m32 --ub-pointer-check=false
// RUN: -m64 --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <unistd.h>
extern char *external_pointer(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char bytes[8];
  read(0, bytes, sizeof bytes);
  bytes[0] = 42;
  char *p = external_pointer();
  if (p)
    *p = 0;
  __VERIFIER_assert(bytes[0] == 42);
}
