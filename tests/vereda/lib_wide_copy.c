// Wide copies preserve whole characters, stop at the proper bound and return dst.
// RUN: --unwind 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <wchar.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  wchar_t lead = __VERIFIER_nondet_uint() & 1 ? 0x1234 : 0;
  wchar_t src[] = {lead, 0x3456, 0};
  wchar_t dst[] = {7, 7, 7, 7};
  __VERIFIER_assert(wcscpy(dst, src) == dst);
  __VERIFIER_assert(dst[0] == lead && dst[1] == (lead ? 0x3456 : 7));
  __VERIFIER_assert(dst[2] == (lead ? 0 : 7) && dst[3] == 7);

  wchar_t padded[] = {8, 8, 8, 8, 8};
  __VERIFIER_assert(wcsncpy(padded, src, 4) == padded);
  __VERIFIER_assert(padded[0] == lead && padded[1] == (lead ? 0x3456 : 0));
  __VERIFIER_assert(padded[2] == 0 && padded[3] == 0 && padded[4] == 8);

  wchar_t raw[] = {0x1234, 0x3456};
  __VERIFIER_assert(wcsncpy(dst, raw, 2) == dst);
  __VERIFIER_assert(dst[0] == raw[0] && dst[1] == raw[1]);
  __VERIFIER_assert(dst[2] == (lead ? 0 : 7) && dst[3] == 7);
  __VERIFIER_assert(wcsncpy(dst, src, 0) == dst && dst[0] == 0x1234);
}
