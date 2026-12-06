// RUN: --unwind 12 -DFN=0
// RUN: --unwind 12 -DFN=0 -m32
// RUN: --unwind 12 -DFN=1
// RUN: --unwind 12 -DFN=1 -m32
// RUN: --unwind 12 -DFN=2
// RUN: --unwind 12 -DFN=2 -m32
// RUN: --unwind 12 -DFN=3
// RUN: --unwind 12 -DFN=3 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <string.h>
#include <wchar.h>
extern size_t __strlcpy_chk(char *, const char *, size_t, size_t);
extern size_t __strlcat_chk(char *, const char *, size_t, size_t);
extern size_t __wcslcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern size_t __wcslcat_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(void) {
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap < 3);
  char d[6] = "a"; wchar_t w[6] = L"a";
#if FN == 0
  __strlcpy_chk(d, "bc", 3, cap);
#elif FN == 1
  __strlcat_chk(d, "bc", 3, cap);
#elif FN == 2
  __wcslcpy_chk(w, L"bc", 3, cap);
#elif FN == 3
  __wcslcat_chk(w, L"bc", 3, cap);
#endif
  assert(0);
}
