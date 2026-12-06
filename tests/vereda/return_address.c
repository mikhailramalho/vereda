// RUN: --incremental-bmc --max-k-step 8
// RUN: --no-incremental-bmc --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A frame keeps its own value through nested calls and resumed loop walks.
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
static void *volatile saved;

__attribute__((noinline)) static void nested(void) {
  void *p = __builtin_return_address(0);
  saved = p;
  assert(__builtin_return_address(0) == saved);
}

int main(void) {
  void *p = __builtin_return_address(0);
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 2 && n <= 4);
  for (int i = 0; i < n; ++i) {
    nested();
    assert(__builtin_return_address(0) == p);
    saved = p;
    assert(saved == __builtin_return_address(0));
  }
}
