// With NDEBUG, <assert.h>'s assert checks nothing, under --multi-property
// too (#540).
// RUN: --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define NDEBUG
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  assert(x != 2);
  return 0;
}
