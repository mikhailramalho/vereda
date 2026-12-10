// RUN: -m32 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m32 --unwind 2 -DCASE=2
// RUN: -m64 --unwind 2 -DCASE=2
// RUN: -m64 --unwind 2 -DCASE=3
// EXPECT: ^VERIFICATION FAILED$
// A name ending in printf is not sufficient to trust libc count bounds.
#include <assert.h>
#if CASE == 1
extern int opaque_printf(const char *, ...);
#define output opaque_printf
#elif CASE == 2
extern void printf(const char *, ...);
#define output printf
#else
extern __attribute__((preserve_most)) int wrong_abi_printf(const char *, ...) __asm__("printf");
#define output wrong_abi_printf
#endif
int main(void) {
  int n = 0;
  output("%d%n", 7, &n);
  assert(n >= 0);
  return 0;
}
