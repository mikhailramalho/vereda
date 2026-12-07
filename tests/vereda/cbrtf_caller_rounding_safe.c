// RUN: -m32 --unwind 28
// RUN: -m64 --unwind 28
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Narrow the nearest double kernel in each caller mode, with the sign
// already applied. Native x86-64 glibc 2.42 oracle bits.
#include <fenv.h>
extern float cbrtf(float);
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
      {0x00000000U, 0x80000000U, 0x26a14518U, 0x2a7fffffU, 0x2a800000U,
       0x3f800000U, 0x3f800000U, 0x3f800000U, 0x54cb2ff5U, 0xbf800000U,
       0x3fa14518U, 0xc76783f5U, 0x53a429c4U, 0xba12823cU, 0xb785798fU,
       0xbe970f51U, 0xbacea46bU, 0x4ff86105U, 0xb0541a04U, 0xbee1f513U,
       0x3c84ce71U, 0x3360de98U, 0xba16f233U, 0xc004707dU, 0xb43e88dbU,
       0x31278ec3U, 0x4197d5b6U},
      {0x00000000U, 0x80000000U, 0x26a14517U, 0x2a7fffffU, 0x2a800000U,
       0x3f7fffffU, 0x3f800000U, 0x3f800000U, 0x54cb2ff4U, 0xbf800000U,
       0x3fa14517U, 0xc76783f5U, 0x53a429c3U, 0xba12823dU, 0xb785798fU,
       0xbe970f51U, 0xbacea46bU, 0x4ff86105U, 0xb0541a04U, 0xbee1f513U,
       0x3c84ce71U, 0x3360de98U, 0xba16f233U, 0xc004707dU, 0xb43e88dbU,
       0x31278ec2U, 0x4197d5b5U},
      {0x00000000U, 0x80000000U, 0x26a14518U, 0x2a800000U, 0x2a800000U,
       0x3f800000U, 0x3f800000U, 0x3f800001U, 0x54cb2ff5U, 0xbf800000U,
       0x3fa14518U, 0xc76783f4U, 0x53a429c4U, 0xba12823cU, 0xb785798eU,
       0xbe970f50U, 0xbacea46aU, 0x4ff86106U, 0xb0541a03U, 0xbee1f512U,
       0x3c84ce72U, 0x3360de99U, 0xba16f232U, 0xc004707cU, 0xb43e88daU,
       0x31278ec3U, 0x4197d5b6U},
      {0x00000000U, 0x80000000U, 0x26a14517U, 0x2a7fffffU, 0x2a800000U,
       0x3f7fffffU, 0x3f800000U, 0x3f800000U, 0x54cb2ff4U, 0xbf800000U,
       0x3fa14517U, 0xc76783f4U, 0x53a429c3U, 0xba12823cU, 0xb785798eU,
       0xbe970f50U, 0xbacea46aU, 0x4ff86105U, 0xb0541a03U, 0xbee1f512U,
       0x3c84ce71U, 0x3360de98U, 0xba16f232U, 0xc004707cU, 0xb43e88daU,
       0x31278ec2U, 0x4197d5b5U}};
  volatile float source = 2;
  float repeated = source;
  const unsigned repeat_expected[4] = {0x3fa14518U, 0x3fa14517U, 0x3fa14518U,
                                       0x3fa14517U};
  for (unsigned m = 0; m < 4; ++m) {
    fesetround(modes[m]);
    union {
      unsigned u;
      float f;
    } a = {.f = cbrtf(repeated)}, b = {.f = cbrtf(repeated)};
    __VERIFIER_assert(a.u == repeat_expected[m] && b.u == repeat_expected[m]);
    for (unsigned i = 0; i < 27; ++i) {
      volatile union {
        unsigned u;
        float f;
      } x = {.u = inputs[i]};
      union {
        unsigned u;
        float f;
      } r = {.f = cbrtf(x.f)};
      if ((expected[m][i] & 0x7fffffffU) > 0x7f800000U)
        __VERIFIER_assert(__builtin_isnan(r.f));
      else
        __VERIFIER_assert(r.u == expected[m][i]);
      __VERIFIER_assert(fegetround() == modes[m]);
    }
  }
}
