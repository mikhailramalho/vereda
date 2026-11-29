// The same memset clears buf[5] when n is 6, 7 or 8.
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 14  __VERIFIER_assert$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  char buf[16];
  memset(buf, 1, sizeof buf);
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  if (n <= m && m <= 8) {
    memset(buf, 0, n);
    __VERIFIER_assert(buf[5] == 1);
  }
  return 0;
}
