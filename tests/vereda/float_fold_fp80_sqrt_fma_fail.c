// sqrtl, hypotl and fmal on long double constants give x87's results: the
// expected bits are those of the host's x87 sqrtl and hypotl and glibc's
// fmal. The arguments are set in another function so that clang cannot
// fold the calls itself (#614). One bit off in hypotl's result fails.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.assertion\.5\]  line 48  __VERIFIER_assert$
// EXPECT: ^VERIFICATION FAILED$
#include <math.h>
#include <string.h>

extern void __VERIFIER_assert(int);

long double two, half, big, tiny, sn, qn;

static long double make(unsigned short top, unsigned long long sig) {
  unsigned char b[sizeof(long double)] = {0};
  long double x;
  memcpy(b, &sig, 8);
  memcpy(b + 8, &top, 2);
  memcpy(&x, b, sizeof x);
  return x;
}

static int is(long double x, unsigned short top, unsigned long long sig) {
  unsigned long long s;
  unsigned short e;
  memcpy(&s, &x, 8);
  memcpy(&e, (char *)&x + 8, 2);
  return s == sig && e == top;
}

void init(void) {
  two = 2.0L;
  half = 0.5L;
  big = 1e4000L;
  tiny = 4e-4951L;
  sn = make(0x7fff, 0x8000000000001234ULL);
  qn = make(0xffff, 0xc000000000005678ULL);
}

int main(void) {
  init();
  __VERIFIER_assert(is(sqrtl(two), 0x3fff, 0xb504f333f9de6484ULL));
  __VERIFIER_assert(is(sqrtl(half), 0x3ffe, 0xb504f333f9de6484ULL));
  __VERIFIER_assert(is(sqrtl(big), 0x59f2, 0xe7b64e4de2fc4251ULL));
  __VERIFIER_assert(is(sqrtl(tiny), 0x1fe0, 0xb504f333f9de6484ULL));
  __VERIFIER_assert(is(hypotl(half, two), 0x4000, 0x83f07b357f6837acULL));
  __VERIFIER_assert(is(fmal(sn, 1.0L, two), 0x7fff, 0xc000000000001234ULL));
  __VERIFIER_assert(is(fmal(two, 3.0L, sn), 0x7fff, 0xc000000000001234ULL));
  __VERIFIER_assert(is(fmal(sn, 1.0L, qn), 0xffff, 0xc000000000005678ULL));
  return 0;
}
