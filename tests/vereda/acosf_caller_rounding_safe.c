// RUN: -m32 --unwind 28
// RUN: -m64 --unwind 28
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Narrow the nearest double acos kernel in each caller mode. Native x86-64
// glibc 2.42 oracle bits.
#include <fenv.h>
extern float acosf(float);
extern void __VERIFIER_assert(int);
int main(void) {
  const int modes[4] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
  const unsigned inputs[27] = {
      0x00000000U, 0x80000000U, 0x00000001U, 0x007fffffU, 0x00800000U,
      0x3f7fffffU, 0x3f800000U, 0x3f800001U, 0x7f7fffffU, 0xbf800000U,
      0x40000000U, 0xd73d5903U, 0x7c070371U, 0xaf3ff137U, 0xa7912315U,
      0xbcd26413U, 0xb186a41bU, 0x70e9cf93U, 0x921198ccU, 0xbdb008fdU,
      0x368ef7acU, 0x1b2d8143U, 0xaf51ea81U, 0xc10dc914U, 0x9dd31786U,
      0x148f9029U, 0x45d5a549U};
  const unsigned expected[4][27] = {
      {0x3fc90fdbU, 0x3fc90fdbU, 0x3fc90fdbU, 0x3fc90fdbU, 0x3fc90fdbU,
       0x39b504f3U, 0x00000000U, 0x7fc00000U, 0x7fc00000U, 0x40490fdbU,
       0x7fc00000U, 0x7fc00000U, 0x7fc00000U, 0x3fc90fdbU, 0x3fc90fdbU,
       0x3fcc5983U, 0x3fc90fdbU, 0x7fc00000U, 0x3fc90fdbU, 0x3fd413e5U,
       0x3fc90fb7U, 0x3fc90fdbU, 0x3fc90fdbU, 0x7fc00000U, 0x3fc90fdbU,
       0x3fc90fdbU, 0x7fc00000U},
      {0x3fc90fdaU, 0x3fc90fdaU, 0x3fc90fdaU, 0x3fc90fdaU, 0x3fc90fdaU,
       0x39b504f3U, 0x00000000U, 0x7fc00000U, 0x7fc00000U, 0x40490fdaU,
       0x7fc00000U, 0x7fc00000U, 0x7fc00000U, 0x3fc90fdaU, 0x3fc90fdaU,
       0x3fcc5982U, 0x3fc90fdaU, 0x7fc00000U, 0x3fc90fdaU, 0x3fd413e5U,
       0x3fc90fb6U, 0x3fc90fdaU, 0x3fc90fdaU, 0x7fc00000U, 0x3fc90fdaU,
       0x3fc90fdaU, 0x7fc00000U},
      {0x3fc90fdbU, 0x3fc90fdbU, 0x3fc90fdbU, 0x3fc90fdbU, 0x3fc90fdbU,
       0x39b504f4U, 0x00000000U, 0x7fc00000U, 0x7fc00000U, 0x40490fdbU,
       0x7fc00000U, 0x7fc00000U, 0x7fc00000U, 0x3fc90fdbU, 0x3fc90fdbU,
       0x3fcc5983U, 0x3fc90fdbU, 0x7fc00000U, 0x3fc90fdbU, 0x3fd413e6U,
       0x3fc90fb7U, 0x3fc90fdbU, 0x3fc90fdbU, 0x7fc00000U, 0x3fc90fdbU,
       0x3fc90fdbU, 0x7fc00000U},
      {0x3fc90fdaU, 0x3fc90fdaU, 0x3fc90fdaU, 0x3fc90fdaU, 0x3fc90fdaU,
       0x39b504f3U, 0x00000000U, 0x7fc00000U, 0x7fc00000U, 0x40490fdaU,
       0x7fc00000U, 0x7fc00000U, 0x7fc00000U, 0x3fc90fdaU, 0x3fc90fdaU,
       0x3fcc5982U, 0x3fc90fdaU, 0x7fc00000U, 0x3fc90fdaU, 0x3fd413e5U,
       0x3fc90fb6U, 0x3fc90fdaU, 0x3fc90fdaU, 0x7fc00000U, 0x3fc90fdaU,
       0x3fc90fdaU, 0x7fc00000U}};
  volatile float source = 0;
  float repeated = source;
  const unsigned repeat_expected[4] = {0x3fc90fdbU, 0x3fc90fdaU, 0x3fc90fdbU,
                                       0x3fc90fdaU};
  for (unsigned m = 0; m < 4; ++m) {
    fesetround(modes[m]);
    union {
      unsigned u;
      float f;
    } a = {.f = acosf(repeated)}, b = {.f = acosf(repeated)};
    __VERIFIER_assert(a.u == repeat_expected[m] && b.u == repeat_expected[m]);
    for (unsigned i = 0; i < 27; ++i) {
      volatile union {
        unsigned u;
        float f;
      } x = {.u = inputs[i]};
      union {
        unsigned u;
        float f;
      } r = {.f = acosf(x.f)};
      if ((expected[m][i] & 0x7fffffffU) > 0x7f800000U)
        __VERIFIER_assert(__builtin_isnan(r.f));
      else
        __VERIFIER_assert(r.u == expected[m][i]);
      __VERIFIER_assert(fegetround() == modes[m]);
    }
  }
}
