// RUN: -m32
// RUN: -m64
// RUN: -m32 -DLOCAL_FORMAT=1
// RUN: -m64 -DLOCAL_FORMAT=1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: array bounds violated
// Preserve printf's string check when LLVM could replace the call with puts.
#include <stdio.h>
int main(void) {
  char s[2] = {'a', 'b'};
#ifdef LOCAL_FORMAT
  const char *format = "%s\n";
  printf(format, s);
#else
  printf("%s\n", s);
#endif
}
