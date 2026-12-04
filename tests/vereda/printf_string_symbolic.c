// An address-space-sized interval must not become a native enumeration.
// RUN: --unwind 2 -m32
// RUN: --unwind 2 -m64
// RUN: --unwind 2 -DWIDE=1
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: printf string without a bounded object
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n >= sizeof(wchar_t));
  void *p = malloc(n);
  if (p) {
#ifdef WIDE
    printf("%ls", (wchar_t *)p);
#else
    printf("%1s", (char *)p);
#endif
    free(p);
  }
}
