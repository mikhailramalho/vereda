// puts on a pointer that may be null fails where it is null. The pointer
// goes through a volatile local: glibc declares puts nonnull, so LLVM would
// otherwise drop the null choice before any check sees it.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 14  dereference failure: NULL pointer$
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  const char *volatile s = __VERIFIER_nondet_int() ? "hello" : 0;
  return puts(s) < 0;
}
