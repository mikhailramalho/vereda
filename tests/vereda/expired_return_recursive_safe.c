// RUN: -m64 --unwind 5
// RUN: -m32 --unwind 5
// RUN: --incremental-bmc --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$

#include <assert.h>
__attribute__((noinline)) static void recurse(int n, unsigned char *parent) {
  unsigned char x;
  x = (unsigned char)n;
  if (parent) assert(*parent == n + 1);
  if (n) recurse(n - 1, &x);
  assert(x == n);
}
int main(void) {
  for (int i = 0; i < 3; ++i) recurse(2, 0);
}
