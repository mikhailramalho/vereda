// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct entry { unsigned first, second, third; };
int main(void) {
  struct entry a[16], b[16];
  for (unsigned i = 0; i < 16; ++i) {
    a[i].first = i;
    a[i].second = 42;
  }
  memcpy(b, a, sizeof(a));
  unsigned i = __VERIFIER_nondet_uint() & 15;
  __VERIFIER_assert(b[i].first == i);
  __VERIFIER_assert(b[i].second == 42);
  memset(b, 0, sizeof(b));
  __VERIFIER_assert(b[i].first == 0);
  __VERIFIER_assert(b[i].second == 0);
}
