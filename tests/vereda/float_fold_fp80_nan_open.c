// A long double NaN result that does not fold (#603): a double NaN extended
// natively, whose bits are any NaN's, so the long double's are unknown.
// RUN: --dump-smt-only
// EXPECT: ^\(check-sat\)
// EXPECT-NOT: ^\(assert false\)
#include <stdint.h>
#include <string.h>
extern void __VERIFIER_assert(int);
union ld {
  long double x;
  struct {
    uint64_t sig;
    uint16_t se;
  } b;
};
double d;
void init(void) { d = __builtin_nan("5"); }
int main(void) {
  init();
  long double r = d;
  union ld u;
  memset(&u, 0, sizeof u);
  u.x = r;
  __VERIFIER_assert((u.b.se & 0x7fff) == 0x7fff);
  return 0;
}
