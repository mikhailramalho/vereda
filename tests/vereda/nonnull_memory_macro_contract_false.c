// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
#include <string.h>
extern void contract(void *) __attribute__((nonnull(1)));
extern int __VERIFIER_nondet_int(void);
#define OPERATIONS(p) (contract(p), memcpy(p, a, 0))
int main(void) {
  char a[4] = {0};
  char *p = __VERIFIER_nondet_int() ? a : 0;
  OPERATIONS(p);
}
