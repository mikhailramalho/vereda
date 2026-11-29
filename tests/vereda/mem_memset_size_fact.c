// A memset whose size a branch bounds below the buffer's 16 bytes writes the
// bytes below it and leaves the rest.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  char buf[16];
  memset(buf, 1, sizeof buf);
  unsigned n = __VERIFIER_nondet_uint();
  if (n <= 8) {
    memset(buf, 0, n);
    __VERIFIER_assert(buf[8] == 1 && buf[15] == 1);
    __VERIFIER_assert(n == 0 || buf[0] == 0);
    __VERIFIER_assert(n < 8 || buf[7] == 0);
    __VERIFIER_assert(n > 5 || buf[5] == 1);
  }
  return 0;
}
