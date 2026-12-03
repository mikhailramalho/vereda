// EXPECT: ^VERIFICATION FAILED$
// getenv may give null, and a string with any first character (#773).
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *v = getenv("HOME");
  __VERIFIER_assert(v == 0 || v[0] != 'q');
  return 0;
}
